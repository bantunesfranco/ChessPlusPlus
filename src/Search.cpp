#include "chess/Search.hpp"
#include "chess/ZobristHasher.hpp"
#include "chess/TranspositionTable.hpp"
#include "chess/Eval.hpp"
#include <algorithm>
#include <cstring>
#include <iostream>
#include <ranges>
#include <unordered_set>

#include "chess/PieceSquareTables.hpp"
#include "chess/internal/Bitboard.hpp"

namespace chess {

constexpr Score MATE_THRESHOLD = CHECKMATE - 1000;

inline Score score_to_tt(Score score, Depth depth) {
    if (score > MATE_THRESHOLD)
        return score + depth;     // mate for us
    if (score < -MATE_THRESHOLD)
        return score - depth;     // mate for opponent
    return score;
}

inline Score score_from_tt(Score score, Depth depth) {
    if (score > MATE_THRESHOLD)
        return score - depth;
    if (score < -MATE_THRESHOLD)
        return score + depth;
    return score;
}


// ============================================================================
// Internal Search Helpers (Private to Search.cpp)
// ============================================================================

class HistoryHeuristic {
private:
    std::array<std::array<int, 64>, 64> history{};

public:
    void store(const Square from, const Square to, const Depth d) {
        history[(int)from][(int)to] += d * d;

        // Decay if too large
        if (history[(int)from][(int)to] > 100000) {
            for (auto& row : history)
                for (auto& entry : row)
                    entry /= 2;
        }
    }

    [[nodiscard]] int get_score(const Square from, const Square to) const {
        return history[(int)from][(int)to];
    }

    void clear() {
        for (auto& row : history) row.fill(0);
    }
};

class KillerMoves {
private:
    static constexpr int MAX_DEPTH = 32;
    std::array<std::array<Move, 2>, MAX_DEPTH> killers;

public:
    KillerMoves() { clear(); }

    void store(const Depth d, const Move m) {
        if (d < MAX_DEPTH && killers[d][0] != m) {
            killers[d][1] = killers[d][0];
            killers[d][0] = m;
        }
    }

    [[nodiscard]] bool is_killer(const Depth d, const Move m) const {
        if (d >= MAX_DEPTH) return false;
        return killers[d][0] == m || killers[d][1] == m;
    }

    void clear() {
        for (auto& row : killers) row.fill(Move());
    }
};

struct ScoredMove {
    Move move;
    int score;
};

struct SearchStats {
    uint64_t nodes = 0;
    uint64_t tt_hits = 0;
    uint64_t cutoffs = 0;
    std::chrono::high_resolution_clock::time_point start_time;

    [[nodiscard]] double elapsed_seconds() const {
        const auto now = std::chrono::high_resolution_clock::now();
        return std::chrono::duration<double>(now - start_time).count();
    }
};

// ============================================================================
// Engine::Impl
// ============================================================================

class Engine::Impl {
public:
    SearchConfig config;
    HistoryHeuristic history;
    KillerMoves killers;
    TranspositionTable ttable;
    PieceSquareTables pst;
    Evaluator evaluator;

    SearchStats stats{};
    bool stop_requested = false;

    // Reusable storage for move scoring to avoid allocations
    std::vector<ScoredMove> move_scores;

    Impl();
    explicit Impl(const SearchConfig& cfg);

    SearchResult search_iterative(const Board& board, std::chrono::milliseconds time_limit);
    SearchResult search_fixed_depth(const Board& board, Depth max_depth);

    Score negamax(Board& board, Depth depth, Score alpha, Score beta, Depth ply, int extensions);
    Score quiescence(Board& board, Score alpha, Score beta, Depth ply);
    [[nodiscard]] Score evaluate(const Board& board) const;

    [[nodiscard]] const std::vector<ScoredMove>& score_moves(const MoveList& moves, const Board& board, Move ttmove);

    [[nodiscard]] int move_score(const Move& move, const Board& board, Move ttmove) const;
};

// ============================================================================
// Engine::Impl Implementation
// ============================================================================

Engine::Impl::Impl() : ttable(config.tt_size_mb), evaluator(pst) {
    move_scores.reserve(256);
}

Engine::Impl::Impl(const SearchConfig& cfg) : config(cfg), ttable(cfg.tt_size_mb), evaluator(pst) {
    move_scores.reserve(256);
}

// ============================================================================
// Move Ordering - Critical for Alpha-Beta Efficiency
// ============================================================================

const std::vector<ScoredMove>& Engine::Impl::score_moves(const MoveList& moves, const Board& board, const Move ttmove) {
    // Reuse storage, avoid allocations
    move_scores.clear();
    move_scores.reserve(moves.size());

    for (const auto& move : moves)
        move_scores.emplace_back(move, move_score(move, board, ttmove));

    // Sort by score (descending)
    std::ranges::sort(move_scores, [](const auto& a, const auto& b) { return a.score > b.score; });

    return move_scores;
}

int Engine::Impl::move_score(const Move& move, const Board& board, const Move ttmove) const {
    if (move == ttmove) return 1000000;

    const Square from = move.from();
    const Square to = move.to();

    // Validate squares are in bounds
    if (from < A1 || to < A1 || from > H8 || to > H8 || move == INVALID_MOVE) return 0;

    // Captures - MVV/LVA scoring (always high priority)
    if (move.is_capture()) {
        const auto attacker = board.piece_at(from);
        assert(attacker.has_value() && "Attacker piece should exist for a capture move");

        // Check en passant first since it's a special capture type
        if (move.is_en_passant())
            return 500000 + (PIECE_VALUES[PAWN] * 10 - PIECE_VALUES[PAWN]);

        const auto victim   = board.piece_at(to);
        assert(victim.has_value() && "Victim piece should exist for a capture move");

        return 500000 + (PIECE_VALUES[victim->type] * 10 - PIECE_VALUES[attacker->type]);
    }

    // Quiet moves: use piece-square tables + history heuristic
    try {
        const auto piece = board.piece_at(from);
        if (!piece) return 0;

        // Get PST values for from and to squares
        const int phase = evaluator.get_phase(board);
        const int pst_from = pst.get_value(piece->type, from, piece->color, phase);
        const int pst_to = pst.get_value(piece->type, to, piece->color, phase);

        // Pieces moving to better squares get higher priority
        const int pst_score = (pst_to - pst_from) * 10;  // Scale up positional difference

        // Add history heuristic on top
        const int hist_score = history.get_score(from, to);

        return 1000 + pst_score + hist_score;  // Base of 1000 for quiet moves
    } catch (...) {
        return 1000;  // Fallback
    }
}

Score Engine::Impl::quiescence(Board& board, Score alpha, Score beta, Depth ply) {
    stats.nodes++;

    const Score stand_pat = evaluate(board);
    if (stand_pat >= beta) return beta;
    if (stand_pat > alpha) alpha = stand_pat;

    MoveList moves;
    board.generate_captures(moves);

    // MVV/LVA ordering
    auto score_capture = [&](const Move& m) -> int {
        const auto victim = board.piece_at(m.to());
        const auto attacker = board.piece_at(m.from());
        int base = 0;
        if (victim && attacker)
            base = PIECE_VALUES[victim->type] * 10 - PIECE_VALUES[attacker->type];
        if (m.flag() == MoveFlag::PROMOTION || m.flag() == MoveFlag::CAPTURE_PROMOTION)
            base += PIECE_VALUES[QUEEN];
        return base;
    };

    std::ranges::sort(moves, [&](const Move& a, const Move& b){
        return score_capture(a) > score_capture(b);
    });

    for (const auto& move : moves) {
        board.make_move(move);
        const Score score = -quiescence(board, -beta, -alpha, ply + 1);
        board.undo_move();

        if (score >= beta) return beta;
        if (score > alpha) alpha = score;
    }

    return alpha;
}

Score Engine::Impl::negamax(Board& board, Depth depth, Score alpha, Score beta, const Depth ply, int extensions) {
    const Score original_alpha = alpha;

    // TT lookup — only apply cutoffs away from root
    Move ttmove = INVALID_MOVE;
    if (config.use_transposition_table) {
        if (const auto entry = ttable.lookup(board.zobrist_hash(), depth)) {
            if (entry->best_move != INVALID_MOVE) {
                ttmove = entry->best_move;
            }
            const Score tt_score = score_from_tt(entry->score, ply);

            if (ply > 0) {
                if (entry->flag == EXACT)
                    return tt_score;
                if (entry->flag == LOWER_BOUND)
                    alpha = std::max(alpha, tt_score);
                else if (entry->flag == UPPER_BOUND)
                    beta = std::min(beta, tt_score);

                if (alpha >= beta)
                    return tt_score;
            }
        }
    }

    stats.nodes++;

    // Check extension — capped to prevent runaway depth
    const bool in_check = board.is_in_check();
    constexpr int MAX_EXTENSIONS = 16;
    if (in_check && extensions < MAX_EXTENSIONS) {
        depth += 1;
        extensions += 1;
    }

    if (depth <= 0)
        return quiescence(board, alpha, beta, ply);

    MoveList moves;
    board.generate_moves(moves);
    if (moves.empty())
        return in_check ? -CHECKMATE + ply : 0;

    if (board.is_50_move_draw() || board.is_threefold_repetition())
        return 0;

    std::vector<ScoredMove> scored_moves = score_moves(moves, board, ttmove);

    Score best_score = -CHECKMATE;
    Move  best_move  = INVALID_MOVE;
    bool  first_move = true;

    for (const auto& [move, _] : scored_moves) {
        board.make_move(move);

        int reduction = 0;
        if (!first_move && depth >= 3 && !move.is_capture() && !board.is_in_check())
            reduction = (depth >= 6) ? 2 : 1;

        const Depth reduced_depth = depth - 1 - reduction;

        Score score;
        if (first_move && ply == 1) {
            score = -negamax(board, depth - 1, -beta, -alpha, ply + 1, extensions);
            first_move = false;
        } else {
            score = -negamax(board, reduced_depth, -alpha - 1, -alpha, ply + 1, extensions);
            if (score > alpha)
                score = -negamax(board, depth - 1, -beta, -alpha, ply + 1, extensions);
        }

        board.undo_move();

        if (score > best_score) {
            best_score = score;
            best_move  = move;
        }

        alpha = std::max(alpha, score);

        if (alpha >= beta) {
            stats.cutoffs++;
            if (ply > 0 && !move.is_capture())
                killers.store(ply, move);
            break;
        }
    }

    if (ply > 0 && best_move != INVALID_MOVE && !best_move.is_capture())
        history.store(best_move.from(), best_move.to(), depth);

    Flag flag;
    if (best_score <= original_alpha)  flag = UPPER_BOUND;
    else if (best_score >= beta)       flag = LOWER_BOUND;
    else                               flag = EXACT;

    if (best_move != INVALID_MOVE && config.use_transposition_table)
        ttable.store(board.zobrist_hash(), score_to_tt(best_score, depth), depth, flag, best_move);

    return best_score;
}

// SearchResult Engine::Impl::search_iterative(const Board& board, const std::chrono::milliseconds time_limit) {
//     stats.start_time = std::chrono::high_resolution_clock::now();
//     stop_requested   = false;
//     stats.nodes      = 0;
//
//     SearchResult best_result{};
//     Board working_board = board;
//
//     for (int depth = 1; depth <= config.max_depth; ++depth) {
//         // Check if we're out of time BEFORE starting a new depth
//         if (depth > 1 && stats.elapsed_seconds() * 1000 > time_limit.count()) {
//             break;
//         }
//
//         MoveList moves;
//         working_board.generate_moves(moves);
//         if (moves.empty()) break;
//
//         Score alpha      = -CHECKMATE;
//         Score beta       =  CHECKMATE;
//         Score best_score = -CHECKMATE;
//         Move  best_move  = INVALID_MOVE;
//
//         Move ttmove = INVALID_MOVE;
//         if (config.use_transposition_table) {
//             if (const auto entry = ttable.lookup(working_board.zobrist_hash(), depth)) {
//                 if (entry->best_move != INVALID_MOVE)
//                     ttmove = entry->best_move;
//             }
//         }
//
//         std::vector<ScoredMove> scored_moves = score_moves(moves, working_board, ttmove);
//
//         bool first_move = true;
//
//         for (const auto& [move, _] : scored_moves) {
//             working_board.make_move(move);
//
//             int reduction = 0;
//             if (!first_move && depth >= 3 && !move.is_capture())
//                 reduction = (depth >= 6) ? 2 : 1;
//
//             Score score;
//             if (first_move) {
//                 score      = -negamax(working_board, depth - 1, -beta, -alpha, 1, 0);
//                 first_move = false;
//             } else {
//                 score = -negamax(working_board, depth - 1 - reduction, -alpha - 1, -alpha, 1, 0);
//                 if (score > alpha)
//                     score = -negamax(working_board, depth - 1, -beta, -alpha, 1, 0);
//             }
//
//             working_board.undo_move();
//
//             if (score > best_score) {
//                 best_score = score;
//                 best_move  = move;
//             }
//
//             alpha = std::max(alpha, score);
//             if (alpha >= beta) break;
//         }
//
//         // Store the result from this completed depth
//         best_result = { best_move, best_score, (Depth)depth, stats.nodes, stats.elapsed_seconds() };
//
//         // Notify callback about completion
//         if (config.on_iteration_complete)
//             config.on_iteration_complete(best_result);
//     }
//
//     return best_result;
// }

    SearchResult Engine::Impl::search_iterative(const Board& board, const std::chrono::milliseconds time_limit) {
    stats.start_time = std::chrono::high_resolution_clock::now();
    stop_requested   = false;
    stats.nodes      = 0;

    SearchResult best_result{};
    Board working_board = board;

    std::cout << "[Search] Starting iterative deepening with " << time_limit.count() << "ms time limit" << std::endl;

    for (int depth = 1; depth <= config.max_depth; ++depth) {
        std::cout << "[Search] Checking time before depth " << depth << ": " << stats.elapsed_seconds() * 1000 << "ms elapsed" << std::endl;

        // Check if we're out of time BEFORE starting a new depth
        if (depth > 1 && stats.elapsed_seconds() * 1000 > time_limit.count()) {
            std::cout << "[Search] Time limit exceeded, stopping" << std::endl;
            break;
        }

        std::cout << "[Search] Starting depth " << depth << std::endl;

        MoveList moves;
        working_board.generate_moves(moves);
        std::cout << "[Search] Generated " << moves.size() << " moves at depth " << depth << std::endl;
        if (moves.empty()) break;

        Score alpha      = -CHECKMATE;
        Score beta       =  CHECKMATE;
        Score best_score = -CHECKMATE;
        Move  best_move  = INVALID_MOVE;

        Move ttmove = INVALID_MOVE;
        if (config.use_transposition_table) {
            if (const auto entry = ttable.lookup(working_board.zobrist_hash(), depth)) {
                if (entry->best_move != INVALID_MOVE)
                    ttmove = entry->best_move;
            }
        }

        std::vector<ScoredMove> scored_moves = score_moves(moves, working_board, ttmove);
        std::cout << "[Search] Scored " << scored_moves.size() << " moves" << std::endl;

        bool first_move = true;
        int move_count = 0;

        for (const auto& [move, score] : scored_moves) {
            move_count++;
            std::cout << "[Search] Depth " << depth << " - Processing move " << move_count << "/" << scored_moves.size()
                      << " (score=" << score << ")" << std::endl;

            working_board.make_move(move);

            int reduction = 0;
            if (!first_move && depth >= 3 && !move.is_capture())
                reduction = (depth >= 6) ? 2 : 1;

            Score result_score;
            if (first_move) {
                std::cout << "[Search]   First move, calling negamax(depth=" << (depth-1) << ")" << std::endl;
                result_score = -negamax(working_board, depth - 1, -beta, -alpha, 1, 0);
                first_move = false;
            } else {
                int reduced_depth = depth - 1 - reduction;
                std::cout << "[Search]   Other move, calling negamax(depth=" << reduced_depth << ")" << std::endl;
                result_score = -negamax(working_board, reduced_depth, -alpha - 1, -alpha, 1, 0);
                if (result_score > alpha) {
                    std::cout << "[Search]   Score improved, re-searching with full window" << std::endl;
                    result_score = -negamax(working_board, depth - 1, -beta, -alpha, 1, 0);
                }
            }

            std::cout << "[Search]   Negamax returned: " << result_score << std::endl;

            working_board.undo_move();

            if (result_score > best_score) {
                best_score = result_score;
                best_move  = move;
                std::cout << "[Search]   New best move!" << std::endl;
            }

            alpha = std::max(alpha, result_score);
            if (alpha >= beta) {
                std::cout << "[Search]   Beta cutoff!" << std::endl;
                break;
            }
        }

        std::cout << "[Search] Depth " << depth << " completed: best_move=" << (best_move != INVALID_MOVE ? "valid" : "INVALID")
                  << ", score=" << best_score << ", nodes=" << stats.nodes << std::endl;

        best_result = { best_move, best_score, (Depth)depth, stats.nodes, stats.elapsed_seconds() };

        if (config.on_iteration_complete)
            config.on_iteration_complete(best_result);
    }

    std::cout << "[Search] Final result: depth=" << best_result.depth << ", nodes=" << best_result.nodes_searched
              << ", time=" << best_result.search_time << "s" << std::endl;

    return best_result;
}

SearchResult Engine::Impl::search_fixed_depth(const Board& board, const Depth max_depth) {
    stats.start_time = std::chrono::high_resolution_clock::now();
    stop_requested   = false;
    stats.nodes      = 0;

    SearchResult result{};
    Board working_board = board;  // Work on a copy

    MoveList moves;
    working_board.generate_moves(moves);
    if (moves.empty()) return result;

    Score alpha      = -50000;
    Score beta       =  50000;
    Score best_score = -50000;
    Move  best_move  = INVALID_MOVE;

    Move ttmove = INVALID_MOVE;
    if (config.use_transposition_table) {
        if (const auto entry = ttable.lookup(working_board.zobrist_hash(), max_depth)) {
            if (entry->best_move != INVALID_MOVE)
                ttmove = entry->best_move;
        }
    }

    std::vector<ScoredMove> scored_moves = score_moves(moves, working_board, ttmove);

    bool first_move = true;

    for (const auto& [move, _] : scored_moves) {
        working_board.make_move(move);

        int reduction = 0;
        // Fixed: consistent LMR
        if (!first_move && max_depth >= 3 && !move.is_capture())
            reduction = (max_depth >= 6) ? 2 : 1;

        Score score;
        if (first_move) {
            score      = -negamax(working_board, max_depth - 1, -beta, -alpha, 1, 0);
            first_move = false;
        } else {
            score = -negamax(working_board, max_depth - 1 - reduction, -alpha - 1, -alpha, 1, 0);
            if (score > alpha)
                score = -negamax(working_board, max_depth - 1, -beta, -alpha, 1, 0);
        }

        working_board.undo_move();

        if (score > best_score) {
            best_score = score;
            best_move  = move;
        }

        alpha = std::max(alpha, score);
        if (alpha >= beta) break;
    }

    // Fixed: removed history.store from root

    result = { best_move, best_score, max_depth, stats.nodes, stats.elapsed_seconds() };
    return result;
}

Score Engine::Impl::evaluate(const Board& board) const {
    return evaluator.evaluate(board);
}

// ============================================================================
// Engine Implementation
// ============================================================================

Engine::Engine() : impl(std::make_unique<Impl>()) {}

Engine::Engine(const SearchConfig& config) : impl(std::make_unique<Impl>(config)) {}

Engine::~Engine() = default;

void Engine::set_config(const SearchConfig& config) const {
    impl->config = config;
}

SearchConfig Engine::get_config() const {
    return impl->config;
}

void Engine::set_tt_size(const int mb) const {
    impl->config.tt_size_mb = mb;
    impl->ttable.resize(mb);
}

void Engine::clear_cache() const {
    impl->ttable.clear();
    impl->history.clear();
    impl->killers.clear();
}

Score Engine::evaluate(const Board& board) const {
    return impl->evaluate(board);
}

void Engine::stop_search() const {
    impl->stop_requested = true;
}

SearchResult Engine::find_best_move(const Board& board, const std::chrono::milliseconds time_limit) const {
    return impl->search_iterative(board, time_limit);
}

SearchResult Engine::find_best_move(const Board& board, const Depth max_depth) const {
    return impl->search_fixed_depth(board, max_depth);
}

SearchResult Engine::find_best_move(const Board& board, const int max_depth, const std::chrono::milliseconds time_limit) const {
    impl->config.max_depth = max_depth;
    return impl->search_iterative(board, time_limit);
}

std::vector<Move> Engine::get_principal_variation(Board board, const int depth) const {
    std::vector<Move> pv;
    std::unordered_set<uint64_t> seen_hashes;

    for (int i = 0; i < depth; ++i) {
        const uint64_t hash = board.zobrist_hash();
        if (seen_hashes.count(hash)) break;  // cycle detected
        seen_hashes.insert(hash);

        // Check if position is terminal
        MoveList legal_moves;
        board.generate_moves(legal_moves);
        if (legal_moves.empty()) break;  // No legal moves

        const auto entry = impl->ttable.lookup(hash, std::numeric_limits<Depth>::max()); // any depth
        if (!entry || entry->best_move == INVALID_MOVE) break;

        // Make sure move is legal in current position
        bool found = false;
        for (const auto& legal : legal_moves) {
            if (legal == entry->best_move) {
                found = true;
                break;
            }
        }

        if (!found) break;  // Move not in legal move list

        pv.push_back(entry->best_move);
        board.make_move(entry->best_move);
    }
    return pv;
}

MoveList Engine::get_ranked_moves(const Board& board) const {
    MoveList moves;
    board.generate_moves(moves);

    if (moves.empty())
        return moves;

    // Create a local scored list to avoid span invalidation issues
    std::vector<std::pair<int, Move>> scored;
    scored.reserve(moves.size());

    for (const auto& move : moves) {
        // Check if move is valid before scoring
        if (move == INVALID_MOVE)
            continue;

        int score = impl->move_score(move, board, INVALID_MOVE);
        scored.emplace_back(score, move);
    }

    // Sort by score descending
    std::ranges::sort(scored, [](const auto& a, const auto& b) {
        return a.first > b.first;
    });

    // Build ranked move list
    MoveList ranked;
    for (const auto& [score, move] : scored) {
        ranked.add(move);
    }

    return ranked;
}

Engine::Analysis Engine::analyze(const Board& board, const int depth) const {
    const auto result = find_best_move(board, depth);

    Analysis analysis;
    analysis.best_move = result.best_move;
    analysis.score = result.score;
    analysis.depth = result.depth;
    analysis.pv = get_principal_variation(board, depth);

    return analysis;
}

void Engine::set_progress_callback(const std::function<void(int depth, uint64_t nodes)>& callback) {
    // Store callback for iterative deepening
    impl->config.on_iteration_complete = [callback](const SearchResult& result) {
        callback(result.depth, result.nodes_searched);
    };
}

}  // namespace chess