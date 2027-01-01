#include "chess/Uci.hpp"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <istream>
#include <mutex>
#include <optional>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>

#include "chess/Board.hpp"
#include "chess/Eval.hpp"
#include "chess/Search.hpp"

namespace chess {

namespace {

using std::chrono::milliseconds;

constexpr int MAX_HASH_MB = 4096;

// Kept back on every move for the time it takes to exchange messages with the GUI
constexpr milliseconds MOVE_OVERHEAD{50};

// Moves the game is assumed to last when the GUI does not say
constexpr int EXPECTED_MOVES_TO_GO = 16;

/// If the GUI says how many moves the clock has to last for, plan for no more than this
constexpr int MAX_MOVES_TO_GO = 40;

/// More time for the middlegame, where most of the ground is lost, and less for the opening
double phase_factor(const Board& board) {
    if (Evaluator().get_phase(board) <= 10.0 / 24) return 1;  // endgame, such as a rook and two minor pieces each
    return board.fullmove_number() <= 12 ? 0.6 : 1.2;
}

/// Share out the clock: a time to aim for, and a limit for moves that need more thought
void set_clock_limits(SearchLimits& limits, const milliseconds remaining, const milliseconds increment,
                      const int moves_to_go, const double factor) {
    const milliseconds available = std::max(remaining - MOVE_OVERHEAD, milliseconds(1));
    const milliseconds budget = remaining / std::clamp(moves_to_go, 1, MAX_MOVES_TO_GO) + increment * 3 / 4;
    limits.target = std::clamp(milliseconds((int64_t)((double)budget.count() * factor)), milliseconds(1), available);

    // Never spend most of the clock on one move, unless it is the last before new time
    const milliseconds most = moves_to_go == 1 ? available : std::max(available / 3, *limits.target);
    limits.time = std::clamp(*limits.target * 4, *limits.target, most);
}

std::string score_to_uci(const Score score) {
    if (!is_mate(score)) return "cp " + std::to_string(score);
    return "mate " + std::to_string(score > 0 ? mate_distance(score) : -mate_distance(score));
}

class UciSession {
public:
    UciSession(std::istream& in, std::ostream& out) : in(in), out(out) {
        SearchConfig config;
        config.on_iteration_complete = [this](const SearchResult& result) { send_info(result); };
        engine.set_config(config);
    }

    void run() {
        for (std::string line; std::getline(in, line);) {
            std::istringstream args(line);
            std::string command;
            args >> command;
            if (command == "quit") {
                finish_search(true);
                return;
            }
            try {
                handle(command, args);
            } catch (const std::exception& e) {
                send(std::string("info string error: ") + e.what());
            }
        }
        finish_search(infinite);
    }

private:
    std::istream& in;
    std::ostream& out;
    std::mutex out_mutex;  // the search reports from its own thread

    Board board;
    Engine engine;
    bool infinite = false;     // must the current search wait for "stop"?
    std::jthread search;       // last, so that it ends before the rest is destroyed

    void handle(const std::string& command, std::istringstream& args) {
        if (command == "uci") {
            send("id name chess++\nid author Bruno Franco\n"
                 "option name Hash type spin default " + std::to_string(engine.get_config().tt_size_mb) +
                 " min 1 max " + std::to_string(MAX_HASH_MB) + "\noption name Clear Hash type button\nuciok");
        } else if (command == "isready") {
            send("readyok");
        } else if (command == "stop") {
            finish_search(true);
        } else if (command == "ucinewgame") {
            finish_search(true);
            engine.clear_cache();
        } else if (command == "setoption") {
            finish_search(true);
            set_option(args);
        } else if (command == "position") {
            finish_search(true);
            set_position(args);
        } else if (command == "go") {
            finish_search(true);
            go(args);
        }
        // The protocol says to ignore anything else
    }

    void set_option(std::istringstream& args) {
        std::string word, name, value;
        args >> word;  // "name"
        while (args >> word && word != "value") name += (name.empty() ? "" : " ") + word;
        args >> value;

        if (name == "Clear Hash") {
            engine.clear_cache();
        } else if (name == "Hash") {
            std::istringstream number(value);
            int mb = 0;
            if (!(number >> mb)) throw std::invalid_argument("Hash needs a number");
            engine.set_tt_size(std::clamp(mb, 1, MAX_HASH_MB));
        } else {
            throw std::invalid_argument("unknown option " + name);
        }
    }

    void set_position(std::istringstream& args) {
        Board next;
        std::string word;
        args >> word;
        if (word == "startpos") {
            args >> word;
        } else if (word == "fen") {
            std::string fen;
            while (args >> word && word != "moves") fen += (fen.empty() ? "" : " ") + word;
            next.load_fen(fen);
            // Far more pieces than a game can have would have more moves than there is room for
            if (!next.is_valid_position()) throw std::invalid_argument("position cannot occur in a game");
        } else {
            throw std::invalid_argument("position needs startpos or fen");
        }
        while (args >> word) next.make_move(Move::from_uci(word));
        board = std::move(next);  // only once everything was valid
    }

    void go(std::istringstream& args) {
        SearchLimits limits;
        std::optional<milliseconds> remaining;
        milliseconds increment{0};
        int moves_to_go = EXPECTED_MOVES_TO_GO;
        infinite = false;

        const bool white = board.side_to_move() == Color::WHITE;
        for (std::string word; args >> word;) {
            if (word == "infinite") {
                infinite = true;
                continue;
            }
            long long number = 0;
            if (word != "depth" && word != "movetime" && word != "movestogo" && word != "wtime" &&
                word != "btime" && word != "winc" && word != "binc" && word != "nodes" && word != "mate")
                continue;
            if (!(args >> number)) throw std::invalid_argument(word + " needs a number");

            if (word == "depth") limits.depth = (int)std::clamp<long long>(number, 1, MAX_DEPTH);
            else if (word == "mate") limits.depth = (int)std::clamp<long long>(number, 1, MAX_DEPTH / 2) * 2;
            else if (word == "nodes") limits.nodes = (uint64_t)std::max(number, 1LL);
            else if (word == "movetime") limits.time = milliseconds(std::max(number, 1LL));
            else if (word == "movestogo" && number > 0) moves_to_go = (int)std::min<long long>(number, MAX_MOVES_TO_GO);
            else if (word == (white ? "wtime" : "btime")) remaining = milliseconds(number);
            else if (word == (white ? "winc" : "binc")) increment = milliseconds(std::max(number, 0LL));
        }
        if (remaining && !limits.time)
            set_clock_limits(limits, *remaining, increment, moves_to_go, phase_factor(board));
        if (infinite) limits = {.depth = MAX_DEPTH};
        if (!limits.time && !limits.depth && !limits.nodes) infinite = true;  // a bare "go" has no end either
        if (infinite) limits.depth = MAX_DEPTH;

        search = std::jthread([this, limits, board = board, wait = infinite](const std::stop_token& stop) mutable {
            limits.stop = stop;
            const SearchResult result = engine.find_best_move(board, limits);
            if (wait) wait_for(stop);
            send("bestmove " + (result.best_move ? result.best_move->to_uci() : "0000"));
        });
    }

    /// Wait until the search has sent its best move, telling it to hurry if asked to
    void finish_search(const bool stop) {
        if (!search.joinable()) return;
        if (stop) search.request_stop();
        search.join();
    }

    static void wait_for(const std::stop_token& stop) {
        std::mutex mutex;
        std::unique_lock lock(mutex);
        std::condition_variable_any().wait(lock, stop, [] { return false; });
    }

    void send_info(const SearchResult& result) {
        const auto ms = (long long)(result.search_time * 1000);
        std::ostringstream info;
        info << "info depth " << result.depth << " score " << score_to_uci(result.score)
             << " nodes " << result.nodes_searched;
        if (ms > 0) info << " nps " << result.nodes_searched * 1000 / ms;
        info << " time " << ms << " pv";
        for (const Move move : result.pv) info << ' ' << move.to_uci();
        send(info.str());
    }

    void send(const std::string& text) {
        const std::lock_guard lock(out_mutex);
        out << text << std::endl;  // the GUI is waiting, so flush every line
    }
};

}  // namespace

void run_uci(std::istream& in, std::ostream& out) {
    UciSession(in, out).run();
}

}  // namespace chess
