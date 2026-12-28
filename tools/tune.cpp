// Finds evaluation weights from the engine's own games.
//
//     chess-tune play POSITIONS [games=20000] [depth=7] [threads=4] [seed=1]
//     chess-tune fit POSITIONS [passes=400] [pull=30] [result=50]
//
// "play" adds quiet positions from fast games to a file, each with the engine's score and
// the result of its game. "fit" adjusts the weights until the evaluation predicts those
// as well as it can (a stronger pull keeps them closer to the old ones, which avoids
// learning noise), and prints the tables to paste into src/internal/EvalWeights.hpp and
// include/chess/PieceSquareTables.hpp. A better prediction does not have to mean better
// play, so check the result with chess-match.
//
// The scores may come from another engine as well. They are first put on the scale of the
// current evaluation, because the search has margins that depend on it. "result" says how
// much the result of the game counts next to the score, in percent.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <mutex>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "chess.hpp"
#include "internal/EvalTerms.hpp"
#include "internal/Evaluation.hpp"
#include "internal/Fen.hpp"

using namespace chess;
using internal::Term;

namespace {

// ============================================================================
// Playing
// ============================================================================

constexpr int OPENING_PLIES = 8;
constexpr int MAX_GAME_PLIES = 300;
constexpr Score DECIDED_SCORE = 1500;  // a game with four such scores in a row is over
constexpr Score MAX_RECORDED_SCORE = 1000;

// Once this many plies pass without a capture or pawn move, the players are usually just
// shuffling. Learning from that would count the same position dozens of times.
constexpr int MAX_QUIET_PLIES = 20;

struct Recorded {
    std::string fen;
    Score white_score;
};

/// Play one game and return 1 if White won, 0.5 for a draw and 0 if Black won.
/// Returns a negative number if the opening was no good.
double play_game(Engine& engine, std::mt19937& random, const int depth, std::vector<Recorded>& positions) {
    Board board;
    for (int ply = 0; ply < OPENING_PLIES; ++ply) {
        MoveList moves;
        board.generate_moves(moves);
        if (moves.empty()) return -1;
        board.make_move(moves[random() % moves.size()]);
    }

    int decided = 0;
    for (int ply = 0; ply < MAX_GAME_PLIES; ++ply) {
        if (const auto result = board.game_result()) return *result;
        const SearchResult found = engine.find_best_move(board, {.depth = depth});
        const Score white_score = board.side_to_move() == Color::WHITE ? found.score : -found.score;
        if (ply == 0 && std::abs(white_score) > 200) return -1;

        if (std::abs(white_score) < DECIDED_SCORE) decided = 0;
        else if (++decided == 4) return white_score > 0 ? 1 : 0;

        // The evaluation has to judge positions where nothing is about to be taken
        const Move move = *found.best_move;
        if (board.halfmove_clock() < MAX_QUIET_PLIES && !board.is_in_check() && !move.is_capture() && !move.is_promotion() &&
            std::abs(white_score) < MAX_RECORDED_SCORE)
            positions.push_back({board.to_fen(), white_score});
        board.make_move(move);
    }
    return 0.5;
}

void play(const std::string& path, const int games, const int depth, const int threads, const unsigned seed) {
    std::ofstream file(path, std::ios::app);
    if (!file) throw std::runtime_error("Cannot write " + path);

    std::mutex mutex;
    std::atomic<int> next = 0;
    long total = 0;
    std::vector<std::jthread> workers;
    for (int t = 0; t < threads; ++t) workers.emplace_back([&] {
        Engine engine{SearchConfig{.tt_size_mb = 4}};
        for (int game; (game = next++) < games;) {
            std::mt19937 random(seed * 1'000'003u + (unsigned)game);
            std::vector<Recorded> positions;
            double result = -1;
            while (result < 0) {
                positions.clear();
                engine.clear_cache();
                result = play_game(engine, random, depth, positions);
            }
            const std::lock_guard lock(mutex);
            for (const Recorded& p : positions) file << p.fen << ';' << p.white_score << ';' << result << '\n';
            total += (long)positions.size();
            if ((game + 1) % 1000 == 0) std::cerr << game + 1 << " games, " << total << " positions" << std::endl;
        }
    });
}

// ============================================================================
// Fitting
// ============================================================================

struct Table {
    std::string name;
    const Term* terms;  // starting values; nullptr for piece-square tables
    int size;
    int offset;         // of the first term among all weights
};

/// All weights in one row: the tables of EvalWeights.hpp, then the piece-square tables
class Weights {
public:
    std::vector<Table> tables;
    std::vector<std::array<double, 2>> values;  // middlegame and endgame

    Weights() {
        add("MATERIAL", internal::MATERIAL);
        add("PASSED_PAWN", internal::PASSED_PAWN);
        add("ISOLATED_PAWN", internal::ISOLATED_PAWN);
        add("DOUBLED_PAWN", internal::DOUBLED_PAWN);
        add("CONNECTED_PAWN", internal::CONNECTED_PAWN);
        add("PASSED_OWN_KING", internal::PASSED_OWN_KING);
        add("PASSED_ENEMY_KING", internal::PASSED_ENEMY_KING);
        add("PASSED_BLOCKED", internal::PASSED_BLOCKED);
        add("BISHOP_PAIR", internal::BISHOP_PAIR);
        add("ROOK_OPEN_FILE", internal::ROOK_OPEN_FILE);
        add("ROOK_HALF_OPEN_FILE", internal::ROOK_HALF_OPEN_FILE);
        add("OUTPOST", internal::OUTPOST);
        add("THREAT_BY_PAWN", internal::THREAT_BY_PAWN);
        add("THREAT_BY_MINOR", internal::THREAT_BY_MINOR);
        add("THREAT_BY_ROOK", internal::THREAT_BY_ROOK);
        add("HANGING", internal::HANGING);
        add("KNIGHT_MOBILITY", internal::KNIGHT_MOBILITY);
        add("BISHOP_MOBILITY", internal::BISHOP_MOBILITY);
        add("ROOK_MOBILITY", internal::ROOK_MOBILITY);
        add("QUEEN_MOBILITY", internal::QUEEN_MOBILITY);
        add("KING_ATTACK", internal::KING_ATTACK);
        add("SAFE_CHECK", internal::SAFE_CHECK);
        add("WEAK_KING_SQUARES", internal::WEAK_KING_SQUARES);
        add("KING_SHELTER", internal::KING_SHELTER);
        add("PAWN_STORM", internal::PAWN_STORM);

        square_offset = (int)values.size();
        const PieceSquareTables pst;
        const char* names[] = {"PAWN", "KNIGHT", "BISHOP", "ROOK", "QUEEN", "KING"};
        for (int type = 0; type < 6; ++type) {
            tables.push_back({names[type], nullptr, 64, (int)values.size()});
            for (int sq = 0; sq < 64; ++sq)
                values.push_back({(double)pst.get_midgame_value((PieceType)type, (Square)sq, Color::WHITE),
                                  (double)pst.get_endgame_value((PieceType)type, (Square)sq, Color::WHITE)});
        }
    }

    [[nodiscard]] int index_of(const Term* terms, const int index) const {
        for (const Table& table : tables)
            if (table.terms == terms) return table.offset + index;
        throw std::logic_error("The tuner does not know one of the evaluation's tables");
    }
    [[nodiscard]] int index_of(const PieceType type, const Square sq, const Color color) const {
        return square_offset + (int)type * 64 + (color == Color::WHITE ? (int)sq : (int)sq ^ 56);
    }

    /// Learn the left and right half of the endgame piece-square tables together. Only in
    /// the middlegame are they different, because of where the kings castle.
    void mirror_endgame(std::vector<std::array<double, 2>>& gradient) const {
        for (int i = square_offset; i < (int)gradient.size(); i += 8)
            for (int file = 0; file < 4; ++file) {
                double &left = gradient[i + file][1], &right = gradient[i + 7 - file][1];
                left = right = (left + right) / 2;
            }
    }

private:
    int square_offset = 0;

    template <size_t N>
    void add(const std::string& name, const std::array<Term, N>& terms) {
        tables.push_back({name, terms.data(), (int)N, (int)values.size()});
        for (const Term term : terms) values.push_back({(double)term.mg, (double)term.eg});
    }
};

struct Feature {
    int16_t weight;
    int16_t count;  // White's minus Black's
};

struct Sample {
    size_t first;   // features
    uint16_t count;
    float phase;    // 1 in the middlegame, 0 in the endgame
    float score;    // for White
    float result;   // for White, from 0 to 1
    // What an advantage counts: [stronger side][middlegame, endgame]
    std::array<std::array<float, 2>, 2> scale;
    float target = 0;  // expected result for White, made of the score and the result
};

struct Data {
    std::vector<Feature> features;
    std::vector<Sample> samples;
};

/// Records which weights a position uses, instead of adding them up
struct Recorder {
    const Weights& weights;
    std::vector<int>& counts;
    int sign;

    template <size_t N>
    void add(const std::array<Term, N>& table, const int index = 0) {
        counts[weights.index_of(table.data(), index)] += sign;
    }
    void add_square(const PieceType type, const Square sq, const Color color) {
        counts[weights.index_of(type, sq, color)] += sign;
    }
};

double sigmoid(const double score) { return 1 / (1 + std::exp(-score / 200)); }

Data load(const std::string& path, const Weights& weights) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("Cannot read " + path);
    Data data;
    std::vector<int> counts(weights.values.size());
    for (std::string line; std::getline(file, line);) {
        std::istringstream fields(line);
        std::string fen, score, result;
        if (!std::getline(fields, fen, ';') || !std::getline(fields, score, ';') || !std::getline(fields, result))
            throw std::runtime_error("Bad line: " + line);

        const internal::Position pos = internal::parse_fen(fen);
        if (pos.halfmove_clock >= MAX_QUIET_PLIES) continue;  // from an older file
        std::ranges::fill(counts, 0);
        Recorder white{weights, counts, 1}, black{weights, counts, -1};
        internal::visit_terms(pos, white, black);

        Sample sample{data.features.size(), 0, internal::game_phase(pos) / 256.0f,
                      std::stof(score), std::stof(result), {}};
        for (const Color strong : {Color::WHITE, Color::BLACK}) {
            const Term scale = internal::drawish_scale(pos, strong);
            sample.scale[(int)strong] = {(float)scale.mg / internal::FULL_SCALE, (float)scale.eg / internal::FULL_SCALE};
        }
        for (size_t i = 0; i < counts.size(); ++i)
            if (counts[i]) data.features.push_back({(int16_t)i, (int16_t)counts[i]});
        sample.count = (uint16_t)(data.features.size() - sample.first);
        data.samples.push_back(sample);
    }
    return data;
}

struct Prediction {
    double result;
    double mg_slope, eg_slope;  // how much the score changes with each part of a weight
};

Prediction predict(const Data& data, const Sample& sample, const Weights& weights) {
    double mg = 0, eg = 0;
    for (size_t i = sample.first; i < sample.first + sample.count; ++i) {
        const Feature f = data.features[i];
        mg += f.count * weights.values[f.weight][0];
        eg += f.count * weights.values[f.weight][1];
    }
    const auto& scale = sample.scale[eg > 0 ? 0 : 1];
    const double mg_slope = scale[0] * sample.phase, eg_slope = scale[1] * (1 - sample.phase);
    return {sigmoid(mg * mg_slope + eg * eg_slope), mg_slope, eg_slope};
}

/// Mean squared error over some of the samples and, if wanted, its gradient
double error(const Data& data, const size_t from, const size_t to, const Weights& weights,
             std::vector<std::array<double, 2>>* gradient) {
    const int threads = (int)std::max(std::thread::hardware_concurrency(), 2u) - 1;
    std::vector<double> sums(threads);
    std::vector<std::vector<std::array<double, 2>>> parts(threads);
    {
        std::vector<std::jthread> workers;
        for (int t = 0; t < threads; ++t) workers.emplace_back([&, t] {
            auto& part = parts[t];
            if (gradient) part.resize(weights.values.size());
            double sum = 0;
            for (size_t i = from + (to - from) * t / threads; i < from + (to - from) * (t + 1) / threads; ++i) {
                const Sample& sample = data.samples[i];
                const auto [p, mg_slope, eg_slope] = predict(data, sample, weights);
                const double miss = p - sample.target;
                sum += miss * miss;
                if (!gradient) continue;
                const double slope = miss * p * (1 - p);
                for (size_t k = sample.first; k < sample.first + sample.count; ++k) {
                    part[data.features[k].weight][0] += slope * data.features[k].count * mg_slope;
                    part[data.features[k].weight][1] += slope * data.features[k].count * eg_slope;
                }
            }
            sums[t] = sum;
        });
    }
    double total = 0;
    for (int t = 0; t < threads; ++t) {
        total += sums[t];
        if (gradient)
            for (size_t i = 0; i < parts[t].size(); ++i)
                for (int k : {0, 1}) (*gradient)[i][k] += parts[t][i][k] / (double)(to - from);
    }
    return total / (double)(to - from);
}

void print(const Weights& weights) {
    const auto round = [](const double v) { return (int)std::lround(v); };
    for (const Table& table : weights.tables) {
        const auto* values = &weights.values[table.offset];
        if (table.terms) {
            std::printf("    inline constexpr std::array<Term, %d> %s = {{", table.size, table.name.c_str());
            for (int i = 0; i < table.size; ++i)
                std::printf("%s{%d, %d},", i % 8 ? " " : "\n        ", round(values[i][0]), round(values[i][1]));
            std::printf("\n    }};\n");
            continue;
        }
        for (int k : {0, 1}) {
            std::printf("    constexpr int %s_%s[64] = {", table.name.c_str(), k == 0 ? "MG" : "EG");
            for (int i = 0; i < 64; ++i) std::printf("%s%4d,", i % 8 ? " " : "\n        ", round(values[i][k]));
            std::printf("\n    };\n");
        }
    }
}

/// Set what the fit aims for. The scores are multiplied by a factor that makes them agree
/// best with the current evaluation, so that the weights keep their size.
void set_targets(Data& data, const Weights& weights, const double result_share) {
    const auto miss = [&](const double factor) {
        for (Sample& sample : data.samples) sample.target = (float)sigmoid(sample.score * factor);
        return error(data, 0, data.samples.size(), weights, nullptr);
    };
    double best = 1, best_miss = miss(1);
    for (double step = 0.2; step > 0.004; step /= 2)
        for (const double factor : {best - step, best + step})
            if (const double m = miss(factor); m < best_miss) {
                best = factor;
                best_miss = m;
            }
    std::cerr << "scores times " << best << " match the current evaluation best" << std::endl;
    // Results are noisy and scores are an opinion: use both
    for (Sample& sample : data.samples)
        sample.target = (float)(result_share * sample.result + (1 - result_share) * sigmoid(sample.score * best));
}

/// Make all weights bigger or smaller together, so that positions get scores of the same
/// size on average as with the old ones. The search has margins that depend on it.
void keep_size(const Data& data, const Weights& old, Weights& weights) {
    const auto size = [&](const Weights& w) {
        double sum = 0;
        for (const Sample& sample : data.samples) {
            double mg = 0, eg = 0;
            for (size_t i = sample.first; i < sample.first + sample.count; ++i) {
                mg += data.features[i].count * w.values[data.features[i].weight][0];
                eg += data.features[i].count * w.values[data.features[i].weight][1];
            }
            sum += std::abs(mg * sample.phase + eg * (1 - sample.phase));
        }
        return sum;
    };
    const double factor = size(old) / size(weights);
    std::cerr << "new weights times " << factor << " to keep the size of the scores" << std::endl;
    for (auto& value : weights.values)
        for (double& part : value) part *= factor;
}

void fit(const std::string& path, const int passes, const double pull, const double result_share) {
    Weights weights;
    const Weights start = weights;
    Data data = load(path, weights);
    if (data.samples.size() < 1000) throw std::runtime_error("Too few positions");
    set_targets(data, weights, result_share);

    // The last games are kept aside: only positions the fit has never seen show whether
    // it learned something general
    const size_t split = data.samples.size() * 9 / 10;
    std::cerr << data.samples.size() << " positions, error on unseen ones "
              << error(data, split, data.samples.size(), weights, nullptr) << std::endl;

    // Adam: gradient descent with a step size for every weight
    std::vector<std::array<double, 2>> mean(weights.values.size()), square(weights.values.size());
    Weights best = weights;
    double best_error = 1;
    for (int pass = 1; pass <= passes; ++pass) {
        std::vector<std::array<double, 2>> gradient(weights.values.size());
        const double seen = error(data, 0, split, weights, &gradient);
        weights.mirror_endgame(gradient);
        for (size_t i = 0; i < gradient.size(); ++i) {
            for (int k : {0, 1}) {
                // The pull to the old value decides where there is little or no data
                const double g = gradient[i][k] + pull * (weights.values[i][k] - start.values[i][k]);
                mean[i][k] = 0.9 * mean[i][k] + 0.1 * g;
                square[i][k] = 0.999 * square[i][k] + 0.001 * g * g;
                const double m = mean[i][k] / (1 - std::pow(0.9, pass)), s = square[i][k] / (1 - std::pow(0.999, pass));
                weights.values[i][k] -= 1.0 * m / (std::sqrt(s) + 1e-9);
            }
        }
        if (pass % 10 == 0 || pass == passes) {
            const double unseen = error(data, split, data.samples.size(), weights, nullptr);
            if (unseen < best_error) {
                best_error = unseen;
                best = weights;
            }
            if (pass % 50 == 0) std::cerr << "pass " << pass << ": error " << seen << ", on unseen positions " << unseen << std::endl;
        }
    }
    std::cerr << "best on unseen positions: " << best_error << std::endl;
    keep_size(data, start, best);
    print(best);
}

int number(const int argc, char** argv, const int index, const int fallback) {
    if (index >= argc) return fallback;
    const int value = std::atoi(argv[index]);
    if (value < 1) throw std::invalid_argument(std::string("Not a positive number: ") + argv[index]);
    return value;
}

}  // namespace

int main(const int argc, char** argv) try {
    const std::string mode = argc > 2 ? argv[1] : "";
    if (mode == "play") {
        play(argv[2], number(argc, argv, 3, 20000), number(argc, argv, 4, 7), number(argc, argv, 5, 4),
             (unsigned)number(argc, argv, 6, 1));
    } else if (mode == "fit") {
        internal::init_attacks();
        fit(argv[2], number(argc, argv, 3, 400), number(argc, argv, 4, 30) * 1e-8, number(argc, argv, 5, 50) / 100.0);
    } else {
        std::cerr << "Usage: chess-tune play POSITIONS [games=20000] [depth=7] [threads=4] [seed=1]\n"
                     "       chess-tune fit POSITIONS [passes=400] [pull=30] [result=50]\n";
        return 2;
    }
    return 0;
} catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << std::endl;
    return 1;
}
