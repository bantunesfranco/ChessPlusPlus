// Plays a match between two versions of the engine, to measure whether a change helps.
//
//     chess-match NEW OLD [games=300] [time=15] [games at once=4] [seed=1] [hash MB=16] [goal=0] [games file]
//
// The time is in milliseconds: either per move, or on the clock for the whole game plus an
// increment per move, such as 3000+30. Running out of time loses the game.
//
// NEW and OLD are UCI programs, and may be followed by options to set. To measure against
// Stockfish at a chosen strength, for example:
//
//     chess-match chess-uci /usr/games/stockfish,UCI_LimitStrength=true,UCI_Elo=3000 40 120000+1000
//
// Keep a copy of build/release/bin/chess-uci before
// changing the engine, then play the new build against it. Every opening is
// played twice, once with each colour. The result is from NEW's point of view; the
// change is proven only if the Elo range does not include 0. Record it in
// design/match_results.md.
//
// With a goal, such as 30, the match ends as soon as it is clear whether the gain is closer
// to that many Elo or to none, which saves most of the games when a change is clearly good
// or bad. The number of games is then the most that are played.
//
// With a games file, every game is added to it as a line RESULT;WHITE;BLACK;ENDING;MOVES.
// The ending is "rules", "time" or "length". Moves are in UCI notation, and those the
// engines chose are followed by their score (centipawns for the side to move, or #moves
// to mate) and depth, such as g1f3/35/17.
//
// To pause a match, and again to go on: pkill -USR1 chess-match. Every game waits before its
// next move, when no clock is running.
//
// To stop it: Ctrl+C or pkill chess-match. The games being played are finished first; asking a
// second time does not wait for them. It can be continued later, even after a restart: the
// same command with the same games file counts the games that are in it and plays only the
// others. So give every match a file of its own.
//
// Leave at least one processor core free, or the engines disturb each other.
// Needs a POSIX system.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

#include "chess.hpp"

using namespace chess;

namespace {

constexpr int OPENING_PLIES = 8;
constexpr int OPENING_DEPTH = 6;
constexpr Score OPENING_CHOICE = 20;      // centipawns a move may be worse than the best one
constexpr Score MAX_OPENING_SCORE = 40;   // so that neither side starts out better
constexpr int MAX_GAME_PLIES = 300;    // longer games count as draws

/// An engine as given on the command line: PATH or PATH,Option=Value,Option=Value
struct EngineSpec {
    std::string path;
    std::vector<std::pair<std::string, std::string>> options;
};

EngineSpec parse_engine(const std::string& text) {
    size_t end = text.find(',');
    EngineSpec spec{text.substr(0, end), {}};
    while (end != std::string::npos) {
        const size_t start = end + 1;
        end = text.find(',', start);
        const std::string option = text.substr(start, end == std::string::npos ? end : end - start);
        const size_t equals = option.find('=');
        if (equals == 0 || equals == std::string::npos) throw std::invalid_argument("Not an option like Name=Value: " + option);
        spec.options.emplace_back(option.substr(0, equals), option.substr(equals + 1));
    }
    return spec;
}

/// A UCI engine running in its own process
class EngineProcess {
public:
    EngineProcess(const EngineSpec& spec, const int hash_mb) : path(spec.path) {
        int to[2], from[2];  // close-on-exec, so other engines do not inherit them
        if (pipe2(to, O_CLOEXEC) != 0 || pipe2(from, O_CLOEXEC) != 0) throw std::runtime_error("Cannot create a pipe");
        pid = fork();
        if (pid < 0) throw std::runtime_error("Cannot start a process");
        if (pid == 0) {
            std::signal(SIGINT, SIG_IGN);  // Ctrl+C reaches the engines too, but they have to finish their games
            dup2(to[0], STDIN_FILENO);
            dup2(from[1], STDOUT_FILENO);
            execl(path.c_str(), path.c_str(), nullptr);
            _exit(127);
        }
        close(to[0]);
        close(from[1]);
        in = fdopen(to[1], "w");
        out = fdopen(from[0], "r");
        send("uci");
        std::vector<std::string> known;
        wait_for("uciok", &known);
        send("setoption name Hash value " + std::to_string(hash_mb));
        for (const auto& [name, value] : spec.options) {
            check_option(known, name, value);
            send("setoption name " + name + " value " + value);
        }
        send("isready");
        wait_for("readyok");
    }

    ~EngineProcess() {
        send("quit");
        fclose(in);
        fclose(out);
        waitpid(pid, nullptr, 0);
    }

    EngineProcess(const EngineProcess&) = delete;
    EngineProcess& operator=(const EngineProcess&) = delete;

    void send(const std::string& command) {
        std::fputs((command + "\n").c_str(), in);
        std::fflush(in);
    }

    /// Read up to the line that starts with this word and return the word after it.
    /// The lines before it are added to "skipped", if given.
    std::string wait_for(const std::string& word, std::vector<std::string>* skipped = nullptr) {
        char buffer[8192];
        while (std::fgets(buffer, sizeof buffer, out)) {
            const std::string line = buffer;
            if (!line.starts_with(word)) {
                if (skipped) skipped->push_back(line);
                continue;
            }
            const size_t start = line.find_first_not_of(" \r\n", word.size());
            if (start == std::string::npos) return "";
            return line.substr(start, line.find_first_of(" \r\n", start) - start);
        }
        throw std::runtime_error(path + " stopped answering");
    }

private:
    /// Engines ignore options they do not accept, and the match would measure something else
    void check_option(const std::vector<std::string>& known, const std::string& name, const std::string& value) const {
        const auto line = std::ranges::find_if(known, [&](const std::string& l) {
            return l.starts_with("option name " + name + " type ");
        });
        if (line == known.end()) throw std::invalid_argument(path + " has no option " + name);
        int min = 0, max = 0, number = 0;
        char rest = 0;
        const size_t range = line->find(" min ");
        if (range == std::string::npos || std::sscanf(line->c_str() + range, " min %d max %d", &min, &max) != 2) return;
        if (std::sscanf(value.c_str(), "%d%c", &number, &rest) != 1 || number < min || number > max)
            throw std::invalid_argument(name + " must be a number from " + std::to_string(min) + " to " + std::to_string(max));
    }

    std::string path;
    pid_t pid = -1;
    FILE* in = nullptr;
    FILE* out = nullptr;
};

using Opening = std::vector<Move>;

/// The start of a game's line in a games file, without the result and how it ended
std::string game_key(const std::string& white, const std::string& black, const Opening& opening) {
    std::string key = white + ';' + black + ';';
    for (const Move move : opening) key += move.to_uci() + ' ';
    return key;
}

/// White's score in the games that a file already has, by game_key
std::map<std::string, double> finished_games(const std::string& path) {
    std::map<std::string, double> finished;
    std::ifstream file(path);
    for (std::string line; std::getline(file, line);) {
        std::istringstream fields(line);
        std::string result, white, black, ending;
        for (std::string* field : {&result, &white, &black, &ending}) std::getline(fields, *field, ';');
        std::string key = white + ';' + black + ';', move;
        for (int i = 0; i < OPENING_PLIES && fields >> move; ++i) key += move + ' ';
        finished[key] = result == "1-0" ? 1 : result == "0-1" ? 0 : 0.5;
    }
    return finished;
}

/// Sensible openings that differ: every move is picked from those about as good as the best
std::vector<Opening> varied_openings(const size_t count, const unsigned seed) {
    std::mt19937 random(seed);
    Engine judge;
    std::vector<Opening> openings;
    while (openings.size() < count) {
        Board board;
        Opening opening;
        while (opening.size() < OPENING_PLIES) {
            const auto scores = judge.analyze(board, OPENING_DEPTH).move_scores;  // best first
            const auto good = std::ranges::count_if(scores, [&](const auto& scored) {
                return scored.second >= scores.front().second - OPENING_CHOICE;
            });
            opening.push_back(scores[random() % (size_t)good].first);
            board.make_move(opening.back());
        }
        const Score score = judge.find_best_move(board, {.depth = 2 * OPENING_DEPTH}).score;
        if (std::abs(score) < MAX_OPENING_SCORE && std::ranges::find(openings, opening) == openings.end())
            openings.push_back(opening);
    }
    return openings;
}

struct TimeControl {
    int per_move = 0;   // milliseconds, or 0 to play with a clock
    int clock = 0;
    int increment = 0;
};

TimeControl parse_time(const std::string& text) {
    TimeControl time;
    char rest = 0;
    if (std::sscanf(text.c_str(), "%d+%d%c", &time.clock, &time.increment, &rest) == 2 && time.clock > 0 && time.increment >= 0)
        return time;
    time = {};
    if (std::sscanf(text.c_str(), "%d%c", &time.per_move, &rest) == 1 && time.per_move > 0) return time;
    throw std::invalid_argument("Not a time: " + text);
}

std::atomic<int> time_losses = 0;

// Set by signals
std::atomic<bool> paused = false, stopping = false;
static_assert(std::atomic<bool>::is_always_lock_free);

void on_pause(int) { paused = !paused; }

void on_stop(const int signal) {
    stopping = true;
    std::signal(signal, SIG_DFL);  // the next one ends the match at once
}

/// "/score/depth" from the last complete line an engine printed about its search
std::string search_summary(const std::vector<std::string>& lines) {
    for (size_t i = lines.size(); i-- > 0;) {
        if (!lines[i].starts_with("info ") || lines[i].find("bound") != std::string::npos) continue;
        std::istringstream words(lines[i]);
        std::string word, depth, score;
        while (words >> word && word != "pv") {
            if (word == "depth") words >> depth;
            if (word == "score") {
                words >> word >> score;
                if (word == "mate") score = "#" + score;
            }
        }
        if (!depth.empty() && !score.empty()) return "/" + score + "/" + depth;
    }
    return "";
}

struct Record {
    std::string ending = "rules";
    std::string moves;
};

/// 1.0 if White wins, 0.5 for a draw, 0.0 if Black wins. Writes the game down if there is
/// a record to do it in.
double play(EngineProcess& white, EngineProcess& black, const Opening& opening, const TimeControl& time, Record* record) {
    using Clock = std::chrono::steady_clock;
    double clocks[2] = {(double)time.clock, (double)time.clock};  // milliseconds, by color
    Board board;
    std::string position = "position startpos moves";
    for (const Move move : opening) {
        board.make_move(move);
        position += " " + move.to_uci();
        if (record) record->moves += " " + move.to_uci();
    }
    white.send("ucinewgame");
    black.send("ucinewgame");

    for (int ply = 0; ply < MAX_GAME_PLIES; ++ply) {
        if (const auto result = board.game_result()) return *result;
        while (paused && !stopping) std::this_thread::sleep_for(std::chrono::milliseconds(50));
        EngineProcess& engine = board.side_to_move() == Color::WHITE ? white : black;
        double& clock = clocks[(int)board.side_to_move()];
        const auto start = Clock::now();
        engine.send(position);
        if (time.per_move) {
            engine.send("go movetime " + std::to_string(time.per_move));
        } else {
            const std::string increment = std::to_string(time.increment);
            engine.send("go wtime " + std::to_string((int)clocks[0]) + " btime " + std::to_string((int)clocks[1]) +
                        " winc " + increment + " binc " + increment);
        }
        std::vector<std::string> info;
        const std::string move = engine.wait_for("bestmove", record ? &info : nullptr);
        if (!time.per_move) {
            clock -= std::chrono::duration<double, std::milli>(Clock::now() - start).count();
            if (clock < 0) {
                ++time_losses;
                if (record) record->ending = "time";
                return board.side_to_move() == Color::WHITE ? 0 : 1;
            }
            clock += time.increment;
        }
        board.make_move(Move::from_uci(move));  // throws if illegal
        position += " " + move;
        if (record) record->moves += " " + move + search_summary(info);
    }
    if (record) record->ending = "length";
    return 0.5;
}

void print_result(const int wins, const int draws, const int losses) {
    const double games = wins + draws + losses;
    const double score = (wins + draws * 0.5) / games;
    const double variance = (wins * std::pow(1 - score, 2) + draws * std::pow(0.5 - score, 2) +
                             losses * std::pow(score, 2)) / games;
    const double margin = 1.96 * std::sqrt(variance / games);  // 95% confidence
    const auto elo = [](const double s) { return -400 * std::log10(1 / std::clamp(s, 0.001, 0.999) - 1); };
    std::printf("W %d  D %d  L %d  score %.1f%%  Elo %+.0f (%+.0f to %+.0f)\n", wins, draws, losses, 100 * score,
                elo(score), elo(score - margin), elo(score + margin));
}

/// Decides between "no gain" and "the gain is the goal" with 5% risk of error either way
/// (a sequential probability ratio test). Both games with an opening count together, since
/// they are not independent.
class EarlyStop {
public:
    explicit EarlyStop(const double goal) : wanted(1 / (1 + std::pow(10, -goal / 400))) {}

    /// Returns 1 if the goal is reached, -1 if it is out of reach, 0 if it is still open
    int add(const double pair_score) {
        ++pairs;
        sum += pair_score;
        squares += pair_score * pair_score;
        if (pairs < MIN_PAIRS) return 0;
        const double mean = sum / pairs, variance = std::max(squares / pairs - mean * mean, 0.01);
        const double evidence = pairs * (wanted - 0.5) * (2 * mean - wanted - 0.5) / (2 * variance);
        return evidence > LIMIT ? 1 : evidence < -LIMIT ? -1 : 0;
    }

private:
    static constexpr int MIN_PAIRS = 30;
    static constexpr double LIMIT = 2.944;  // log(0.95 / 0.05)
    double wanted, sum = 0, squares = 0;    // scores per game, from 0 to 1
    int pairs = 0;
};

int number_argument(const int argc, char** argv, const int index, const int fallback) {
    if (index >= argc) return fallback;
    const int value = std::atoi(argv[index]);
    if (value < 1) throw std::invalid_argument(std::string("Not a positive number: ") + argv[index]);
    return value;
}

}  // namespace

int main(int argc, char** argv) try {
    if (argc < 3) {
        std::cerr << "Usage: chess-match NEW OLD [games=300] [time=15 or 3000+30] [games at once=4] [seed=1] [hash MB=16] [goal=0] [games file]\n"
                     "NEW and OLD: PATH or PATH,Option=Value,Option=Value\n";
        return 2;
    }
    std::signal(SIGPIPE, SIG_IGN);  // a crashed engine is reported when reading from it
    std::signal(SIGUSR1, on_pause);
    std::signal(SIGINT, on_stop);
    std::signal(SIGTERM, on_stop);
    const int games = (number_argument(argc, argv, 3, 300) + 1) / 2 * 2;  // two per opening
    const TimeControl time = parse_time(argc > 4 ? argv[4] : "15");
    const int workers = std::min(number_argument(argc, argv, 5, 4), games);
    const int hash_mb = number_argument(argc, argv, 7, 16);
    const EngineSpec new_spec = parse_engine(argv[1]), old_spec = parse_engine(argv[2]);
    const int goal = argc > 8 && std::string(argv[8]) != "0" ? number_argument(argc, argv, 8, 0) : 0;
    std::ofstream file;
    if (argc > 9) {
        file.open(argv[9], std::ios::app);
        if (!file) throw std::runtime_error(std::string("Cannot write ") + argv[9]);
    }
    const std::map<std::string, double> finished = argc > 9 ? finished_games(argv[9]) : std::map<std::string, double>();
    const std::vector<Opening> openings = varied_openings(games / 2, number_argument(argc, argv, 6, 1));

    std::atomic<int> next = 0, wins = 0, draws = 0, losses = 0;
    std::mutex error_mutex, file_mutex;
    std::string error;
    std::mutex pair_mutex;
    std::vector<double> first_scores(games / 2, -1);  // of openings with one game finished
    EarlyStop early_stop(goal);
    int verdict = 0;
    {
        std::vector<std::jthread> threads;
        for (int i = 0; i < workers; ++i) threads.emplace_back([&] {
            try {
                EngineProcess new_engine(new_spec, hash_mb), old_engine(old_spec, hash_mb);
                for (int game; !stopping && (game = next++) < games;) {
                    const bool new_is_white = game % 2 == 0;
                    const Opening& opening = openings[game / 2];
                    const std::string white = argv[new_is_white ? 1 : 2], black = argv[new_is_white ? 2 : 1];
                    double white_score = 0;
                    if (const auto known = finished.find(game_key(white, black, opening)); known != finished.end()) {
                        white_score = known->second;
                    } else {
                        Record record;
                        Record* const wanted = file.is_open() ? &record : nullptr;
                        white_score = new_is_white ? play(new_engine, old_engine, opening, time, wanted)
                                                   : play(old_engine, new_engine, opening, time, wanted);
                        if (wanted) {
                            const std::lock_guard lock(file_mutex);
                            file << (white_score == 1 ? "1-0" : white_score == 0 ? "0-1" : "1/2-1/2") << ';' << white << ';'
                                 << black << ';' << record.ending << ';' << record.moves.substr(1) << std::endl;
                        }
                    }
                    const double score = new_is_white ? white_score : 1 - white_score;
                    ++(score == 1 ? wins : score == 0 ? losses : draws);
                    if (!goal) continue;
                    const std::lock_guard lock(pair_mutex);
                    double& first = first_scores[game / 2];
                    if (first < 0) first = score;
                    else if (!verdict && (verdict = early_stop.add((first + score) / 2))) next = games;
                }
            } catch (const std::exception& e) {
                next = games;  // stop the match: the result would mean nothing
                const std::lock_guard lock(error_mutex);
                error = e.what();
            }
        });
    }
    if (!error.empty()) throw std::runtime_error(error);
    if (stopping) std::printf("Stopped after %d of %d games\n", wins + draws + losses, games);
    if (wins + draws + losses > 0) print_result(wins, draws, losses);
    if (goal) std::printf("Goal of +%d Elo: %s\n", goal, verdict > 0 ? "reached" : verdict < 0 ? "out of reach" : "still open");
    if (time_losses > 0) std::printf("%d games were lost on time\n", (int)time_losses);
    return 0;
} catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << std::endl;
    return 1;
}
