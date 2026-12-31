// Talks to small shell scripts that behave like engines, so nothing has to be built first.
#include <cassert>
#include <chrono>
#include <csignal>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>

#include <unistd.h>

#include "UciEngine.hpp"

using namespace std::chrono_literals;

namespace {

/// A script in a temporary directory that lasts as long as this object
class Script {
public:
    explicit Script(const std::string& body) {
        std::string pattern = (std::filesystem::temp_directory_path() / "chess-gui-test-XXXXXX").string();
        directory = mkdtemp(pattern.data());
        std::ofstream(path()) << "#!/bin/sh\n" << body;
        std::filesystem::permissions(path(), std::filesystem::perms::owner_all);
    }
    ~Script() { std::filesystem::remove_all(directory); }
    std::string path() const { return directory + "/engine"; }

private:
    std::string directory;
};

template <typename Condition>
bool eventually(const Condition& condition) {
    for (int i = 0; i < 500; ++i) {
        if (condition()) return true;
        std::this_thread::sleep_for(10ms);
    }
    return false;
}

// Answers after "stop", or by itself if the search has a short limit
const std::string ENGINE = R"(
n=0
while read -r command rest; do
    case "$command" in
        uci) echo "uciok" ;;
        go) n=$((n + 1))
            echo "info string a comment"
            echo "info depth 5 seldepth 9 score cp -$n nodes 1000 nps 2000 time 1 pv e2e4 e7e5"
            case "$rest" in *" 1") echo "bestmove move$n ponder e7e5" ;; esac ;;
        stop) echo "bestmove move$n" ;;
        quit) exit ;;
    esac
done
)";

void test_search() {
    const Script script(ENGINE);
    UciEngine engine(script.path());
    assert(!engine.thinking() && !engine.take_move());

    engine.think("position startpos", 1);
    assert(engine.thinking());
    std::optional<std::string> move;
    assert(eventually([&] { return (move = engine.take_move()).has_value(); }));
    assert(*move == "move1" && !engine.thinking() && !engine.take_move());

    const EngineInfo info = engine.info();
    assert(info.depth == 5 && info.score == -1 && info.nodes == 1000 && info.nodes_per_second == 2000);
    assert((info.line == std::vector<std::string>{"e2e4", "e7e5"}));
    assert(engine.error().empty());
}

void test_cancelled_searches_are_not_reported() {
    const Script script(ENGINE);
    UciEngine engine(script.path());
    engine.think("position startpos", 9999);
    engine.cancel();
    assert(!engine.thinking());
    engine.think("position startpos", 9999);  // starting again also cancels
    engine.think("position startpos", 1);
    std::optional<std::string> move;
    assert(eventually([&] { return (move = engine.take_move()).has_value(); }));
    assert(*move == "move3");
}

void test_mate_scores() {
    const Script script("while read -r c; do case $c in go*) echo 'info depth 1 score mate -2 pv e2e4'; "
                        "echo 'bestmove e2e4' ;; esac; done\n");
    UciEngine engine(script.path());
    engine.think("position startpos", 1);
    assert(eventually([&] { return !engine.thinking(); }));
    assert(chess::is_mate(engine.info().score) && engine.info().score < 0);
    assert(chess::mate_distance(engine.info().score) == 2);
}

void test_strength() {
    // Reports the options it was given as its move
    const Script script(R"(
while read -r command rest; do
    case "$command" in
        uci) echo "option name UCI_LimitStrength type check default false"
             echo "option name UCI_Elo type spin default 1320 min 1320 max 3190"
             echo "uciok" ;;
        setoption) given="$given,${rest##*UCI_}" ;;
        go) echo "bestmove [$(echo "$given" | tr ' ' '_')]"; given= ;;
        quit) exit ;;
    esac
done
)");
    UciEngine engine(script.path());
    assert(eventually([&] { return engine.elo_range().has_value(); }));
    assert(engine.elo_range()->min == 1320 && engine.elo_range()->max == 3190);

    const auto options_before_move = [&] {
        engine.think("position startpos", 1);
        std::optional<std::string> move;
        assert(eventually([&] { return (move = engine.take_move()).has_value(); }));
        return *move;
    };
    assert(options_before_move() == "[]");  // full strength unless asked otherwise
    engine.limit_elo(1500);
    assert(options_before_move() == "[,LimitStrength_value_true,Elo_value_1500]");
    assert(options_before_move() == "[]");  // it remembers
    engine.limit_elo(std::nullopt);
    assert(options_before_move() == "[,LimitStrength_value_false]");

    const Script fixed(ENGINE);
    UciEngine without(fixed.path());
    without.limit_elo(1500);  // harmless
    without.think("position startpos", 1);
    assert(eventually([&] { return !without.thinking(); }));
    assert(!without.elo_range() && without.error().empty());
}

void test_broken_engines() {
    UciEngine missing("/no/such/engine");
    assert(eventually([&] { return !missing.error().empty(); }));
    missing.think("position startpos", 1);  // harmless
    assert(!missing.thinking());

    const Script crash("read -r c; read -r c; exit 1\n");
    UciEngine engine(crash.path());
    engine.think("position startpos", 1000);
    assert(eventually([&] { return !engine.error().empty(); }));
    assert(!engine.thinking());

    // An engine that ignores "quit" must not keep the window from closing
    const Script stubborn("while true; do sleep 1; done\n");
    const auto start = std::chrono::steady_clock::now();
    { UciEngine ignores(stubborn.path()); }
    assert(std::chrono::steady_clock::now() - start < 5s);
}

}  // namespace

int main() {
    std::signal(SIGPIPE, SIG_IGN);
    test_search();
    test_cancelled_searches_are_not_reported();
    test_mate_scores();
    test_strength();
    test_broken_engines();
    std::cout << "Engine tests passed" << std::endl;
    return 0;
}
