// Runs whole UCI sessions through text streams, as a GUI would through pipes.
#include <cassert>
#include <chrono>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "chess/Uci.hpp"

namespace {

std::vector<std::string> run(const std::string& input) {
    std::istringstream in(input);
    std::ostringstream out;
    chess::run_uci(in, out);

    std::cout << "--- " << input << out.str();
    std::vector<std::string> lines;
    std::istringstream split(out.str());
    for (std::string line; std::getline(split, line);) lines.push_back(line);
    return lines;
}

int count(const std::vector<std::string>& lines, const std::string& prefix) {
    int n = 0;
    for (const std::string& line : lines) n += line.starts_with(prefix);
    return n;
}

bool contains(const std::vector<std::string>& lines, const std::string& text) {
    for (const std::string& line : lines)
        if (line.find(text) != std::string::npos) return true;
    return false;
}

void test_handshake() {
    const auto lines = run("uci\nisready\nquit\n");
    assert(count(lines, "id name ") == 1 && count(lines, "id author ") == 1);
    assert(count(lines, "option name Hash type spin") == 1);
    assert(count(lines, "uciok") == 1);
    assert(lines.back() == "readyok");
}

void test_search_output() {
    const auto lines = run("position startpos moves e2e4 e7e5\ngo depth 3\n");
    assert(count(lines, "info depth ") == 3);
    assert(contains(lines, "info depth 3 score cp "));
    assert(contains(lines, " nodes ") && contains(lines, " time ") && contains(lines, " pv "));
    assert(count(lines, "bestmove ") == 1 && lines.back().starts_with("bestmove "));
}

void test_positions() {
    // The mate exists only after the listed moves
    assert(run("position startpos moves f2f3 e7e5 g2g4\ngo depth 2\n").back() == "bestmove d8h4");
    // Without castling, promotion and en passant handled, these move lists would be illegal
    assert(!contains(run("position startpos moves e2e4 e7e5 g1f3 b8c6 f1c4 f8c5 e1g1\n"), "error"));
    assert(!contains(run("position fen k7/4P3/8/8/8/8/8/7K w - - 0 1 moves e7e8q\n"), "error"));

    const auto mate = run("position fen 6k1/5ppp/8/8/8/8/8/R3K3 w - - 0 1\ngo depth 3\n");
    assert(contains(mate, "score mate 1 ") && mate.back() == "bestmove a1a8");
    const auto mated = run("position fen 7k/1R6/8/8/8/8/8/R3K3 b - - 0 1\ngo depth 3\n");
    assert(contains(mated, "score mate -1 "));
    assert(run("position fen 7k/5Q2/6K1/8/8/8/8/8 b - - 0 1\ngo depth 3\n").back() == "bestmove 0000");
}

void test_errors_keep_the_session_alive() {
    // A bad command must not end the session or change the position
    const std::string before = "position fen 6k1/5ppp/8/8/8/8/8/R3K3 w - - 0 1\n";
    for (const std::string bad : {"position fen nonsense\n", "position startpos moves e2e5\n", "position startpos moves xyz\n",
                                  "position\n", "setoption name Hash value lots\n", "setoption name Nope value 1\n"}) {
        const auto lines = run(before + bad + "go depth 2\n");
        assert(contains(lines, "info string error"));
        assert(lines.back() == "bestmove a1a8");
    }
    assert(run("hello\n\nisready\n").back() == "readyok");  // unknown commands are ignored
    assert(run("go depth 0\n").back().starts_with("bestmove "));
    assert(run("go depth 1000 movetime 20\n").back().starts_with("bestmove "));
}

void test_stop() {
    // Stop can arrive before the search has even begun
    for (int i = 0; i < 20; ++i) {
        assert(count(run("go infinite\nstop\nisready\n"), "bestmove ") == 1);
        assert(count(run("go infinite\nquit\n"), "bestmove ") == 1);
    }
    assert(count(run("go infinite\n"), "bestmove ") == 1);  // input closed
    assert(count(run("stop\n"), "bestmove ") == 0);
    // An infinite search waits for stop even if there is nothing left to search
    const auto lines = run("position fen 7k/5Q2/6K1/8/8/8/8/8 b - - 0 1\ngo infinite\nisready\nstop\n");
    assert(lines.size() == 2 && lines[0] == "readyok" && lines[1] == "bestmove 0000");
}

void test_time_control() {
    using namespace std::chrono;
    const auto elapsed = [](const std::string& go) {
        const auto start = steady_clock::now();
        assert(run(go).back().starts_with("bestmove "));
        return duration_cast<milliseconds>(steady_clock::now() - start).count();
    };
    // Upper limits are generous because the machine may be busy
    assert(elapsed("go movetime 100\n") < 1000);
    assert(elapsed("go wtime 3000 btime 600000 winc 0 binc 0\n") < 1500);  // uses White's clock
    assert(elapsed("position startpos moves e2e4\ngo wtime 600000 btime 3000\n") < 1500);  // and Black's
    assert(elapsed("go wtime 1 btime 1\n") < 1000);
    assert(elapsed("go wtime -50 btime 1\n") < 1000);
    // With an hour on the clock, a forced move is still played at once
    assert(elapsed("position fen 7k/8/8/8/8/8/6q1/7K w - - 0 1\ngo wtime 3600000 btime 3600000\n") < 2000);
    assert(elapsed("go wtime 1000 btime 1000 movestogo 1\n") < 2000);
    // The clock has to last for more moves here, so no single one may take much of it
    assert(elapsed("go wtime 4000 btime 4000 movestogo 40\n") < 1500);
    assert(elapsed("go wtime 20000 btime 20000 movestogo 0\n") < 5000);  // means nothing, so it is ignored
    assert(elapsed("go nodes 5000\n") < 1000);
    assert(elapsed("position fen 6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1\ngo mate 1\n") < 1000);
}

void test_options() {
    // More moves than there is room for, in a position that cannot occur
    assert(contains(run("position fen QQQQQQnk/Q5pp/Q6Q/Q6Q/Q6Q/Q6Q/Q6Q/KQQQQQQQ w - - 0 1\ngo depth 1\n"), "error"));
    const auto lines = run("setoption name Hash value 1\nsetoption name Clear Hash\nucinewgame\ngo depth 2\n");
    assert(!contains(lines, "error") && lines.back().starts_with("bestmove "));
}

}  // namespace

int main() {
    test_handshake();
    test_search_output();
    test_positions();
    test_errors_keep_the_session_alive();
    test_stop();
    test_time_control();
    test_options();
    std::cout << "UCI tests passed" << std::endl;
    return 0;
}
