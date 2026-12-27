#include "chess/Search.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <stdexcept>
#include <string>

#include "chess/PieceSquareTables.hpp"
#include "internal/BoardImpl.hpp"
#include "internal/Evaluation.hpp"
#include "internal/Position.hpp"
#include "internal/TranspositionTable.hpp"

namespace chess {

using internal::Bound;
using internal::Position;
using internal::TTEntry;

// ============================================================================
// Internal Search Helpers (Private to Search.cpp)
// ============================================================================

namespace {

using Clock = std::chrono::steady_clock;

constexpr Score INFINITE_SCORE = CHECKMATE + 1;

// Longest line searched, including captures and checks beyond the nominal depth.
// is_mate() recognises mates up to 100 plies away, so this must not be larger.
constexpr int MAX_PLY = 100;
static_assert(MAX_DEPTH < MAX_PLY);

// Move ordering: hash move, captures and promotions, killers, then history
constexpr int TT_MOVE_SCORE = 1'000'000;
constexpr int TACTICAL_SCORE = 500'000;
constexpr int KILLER_SCORE = 90'000;
constexpr int MAX_HISTORY_SCORE = 80'000;

// Half the width of the score window that a new depth starts with, and the first
// depth that uses one
constexpr Score ASPIRATION_WINDOW = 25;
constexpr int ASPIRATION_DEPTH = 5;

// Selective search leaves shallow searches alone
constexpr int MIN_SELECTIVE_DEPTH = 3;

/// How many plies less to search the n-th move. Good moves tend to come first.
int late_move_reduction(const int depth, const int move_number) {
    static const auto table = [] {
        std::array<std::array<int8_t, 64>, MAX_PLY + 1> t{};
        for (int d = 1; d <= MAX_PLY; ++d)
            for (int n = 1; n < 64; ++n)
                t[d][n] = (int8_t)(0.75 + std::log(d) * std::log(n) / 2.25);
        return t;
    }();
    return table[std::min(depth, MAX_PLY)][std::min(move_number, 63)];
}

/// Does a side have anything besides its king and pawns? If not, it may be in
/// zugzwang, where every move makes things worse and passing would be better.
bool has_pieces(const Position& pos, const Color color) {
    const auto& pieces = pos.pieces[(int)color];
    return pos.occupancy[(int)color] != (pieces[(int)PieceType::PAWN] | pieces[(int)PieceType::KING]);
}

class HistoryHeuristic {
private:
    std::array<std::array<int, 64>, 64> history{};

public:
    void store(const Move m, const int depth) {
        int& score = history[(int)m.from()][(int)m.to()];
        score = std::min(score + depth * depth, MAX_HISTORY_SCORE);
    }

    [[nodiscard]] int get_score(const Move m) const {
        return history[(int)m.from()][(int)m.to()];
    }
};

/// Quiet moves that recently caused a cutoff at the same distance from the root
class KillerMoves {
private:
    std::array<std::array<Move, 2>, MAX_PLY> killers{};

public:
    void store(const int ply, const Move m) {
        if (killers[ply][0] == m) return;
        killers[ply][1] = killers[ply][0];
        killers[ply][0] = m;
    }

    [[nodiscard]] bool is_killer(const int ply, const Move m) const {
        return killers[ply][0] == m || killers[ply][1] == m;
    }
};

/// The best line found from each ply
class PrincipalVariation {
private:
    std::array<std::array<Move, MAX_PLY + 1>, MAX_PLY + 1> lines;
    std::array<int, MAX_PLY + 1> lengths{};

public:
    void clear(const int ply) { lengths[ply] = 0; }

    /// Best line at this ply = the move, then the best line of the next ply
    void update(const int ply, const Move m) {
        const int rest = std::min(lengths[ply + 1], MAX_PLY);
        lines[ply][0] = m;
        std::copy_n(lines[ply + 1].begin(), rest, lines[ply].begin() + 1);
        lengths[ply] = rest + 1;
    }

    [[nodiscard]] std::vector<Move> root_line() const {
        return {lines[0].begin(), lines[0].begin() + lengths[0]};
    }
};

// Mate scores count plies from the root. The table stores them counted from the
// position itself, because the same position can occur at different plies.
Score score_to_tt(const Score score, const int ply) {
    if (!is_mate(score)) return score;
    return score > 0 ? score + ply : score - ply;
}

Score score_from_tt(const Score score, const int ply) {
    if (!is_mate(score)) return score;
    return score > 0 ? score - ply : score + ply;
}

struct RootMove {
    Move move;
    Score score = 0;
};

}  // namespace

// ============================================================================
// Engine::Impl
// ============================================================================

class Engine::Impl {
public:
    SearchConfig config;
    std::function<void(int, uint64_t)> progress_callback;
    internal::TranspositionTable ttable;
    PieceSquareTables pst;
    std::atomic<bool> stop_requested = false;

    explicit Impl(const SearchConfig& cfg) : config(cfg), ttable(cfg.tt_size_mb) {}

    /// Search until a limit is reached. With score_all_moves, root_moves gets the
    /// exact score of every legal move; otherwise only the best move's is exact.
    SearchResult search(const Board& board, const SearchLimits& limits, bool score_all_moves,
                        std::vector<RootMove>& root_moves);

    void order_moves(MoveList& moves, const Position& pos, Move ttmove, int ply) const;

private:
    // State of the current search
    HistoryHeuristic history;
    KillerMoves killers;
    PrincipalVariation pv;
    std::vector<Hash> path;      // hashes of the game so far and the line being searched
    size_t root_index = 0;       // where the searched line starts in path
    int root_depth = 0;          // depth of the current iteration
    uint64_t nodes = 0;
    bool aborted = false;
    std::stop_token stop_token;
    std::optional<Clock::time_point> deadline;  // only set once depth 1 is complete

    bool should_abort();
    bool is_repetition(const Position& pos) const;
    bool search_root(const Position& root, int depth, Score alpha, Score beta, bool score_all_moves,
                     std::vector<RootMove>& root_moves);
    Score search_child(const Position& next, int depth, Score alpha, Score beta, int ply, bool after_null = false);
    Score negamax(const Position& pos, int depth, Score alpha, Score beta, int ply, bool after_null);
    Score quiescence(const Position& pos, Score alpha, Score beta, int ply);
    int move_score(Move move, const Position& pos, Move ttmove, int ply) const;
    static std::optional<Score> usable_score(const TTEntry& entry, int depth, Score alpha, Score beta, int ply);
    void store_result(const Position& pos, Score score, int depth, Score alpha, Score beta, int ply, Move best_move);
};

// ============================================================================
// Move Ordering - Critical for Alpha-Beta Efficiency
// ============================================================================

void Engine::Impl::order_moves(MoveList& moves, const Position& pos, const Move ttmove, const int ply) const {
    std::array<std::pair<int, Move>, 256> scored;
    const size_t count = moves.size();
    for (size_t i = 0; i < count; ++i)
        scored[i] = {move_score(moves[i], pos, ttmove, ply), moves[i]};

    std::sort(scored.begin(), scored.begin() + count,
              [](const auto& a, const auto& b) { return a.first > b.first; });

    moves.clear();
    for (size_t i = 0; i < count; ++i) moves.add(scored[i].second);
}

int Engine::Impl::move_score(const Move move, const Position& pos, const Move ttmove, const int ply) const {
    if (move == ttmove) return TT_MOVE_SCORE;

    if (move.is_capture() || move.is_promotion()) {
        // MVV/LVA: most valuable victim first, then least valuable attacker
        int score = TACTICAL_SCORE;
        if (move.is_capture()) {
            const PieceType victim = move.is_en_passant() ? PieceType::PAWN
                                                          : get_piece_type(internal::piece_at(pos, move.to()));
            const PieceType attacker = get_piece_type(internal::piece_at(pos, move.from()));
            score += PIECE_VALUES[(int)victim] * 10 - PIECE_VALUES[(int)attacker];
        }
        if (move.is_promotion()) score += PIECE_VALUES[(int)move.promotion()] * 10;
        return score;
    }

    if (killers.is_killer(ply, move)) return KILLER_SCORE;
    return history.get_score(move);
}

// ============================================================================
// Search Control
// ============================================================================

bool Engine::Impl::should_abort() {
    if (aborted) return true;
    if (stop_requested.load(std::memory_order_relaxed) || stop_token.stop_requested())
        aborted = true;
    else if (deadline && nodes % 1024 == 0 && Clock::now() >= *deadline)
        aborted = true;
    return aborted;
}

/// Within the searched line, one repetition is enough to call a draw: if it was
/// good to repeat once, it will be again. Positions from before the search need a
/// real threefold repetition.
bool Engine::Impl::is_repetition(const Position& pos) const {
    const size_t current = path.size() - 1;
    int earlier = 0;
    // Same side to move, and no captures or pawn moves in between
    for (size_t back = 4; back <= pos.halfmove_clock && back <= current; back += 2) {
        if (path[current - back] != pos.zobrist_hash) continue;
        if (current - back >= root_index || ++earlier == 2) return true;
    }
    return false;
}

// ============================================================================
// Transposition Table
// ============================================================================

/// The stored score, if it settles the search of a position with this window. An open
/// window is searched anyway, because stopping here would lose the rest of the
/// principal variation.
std::optional<Score> Engine::Impl::usable_score(const TTEntry& entry, const int depth, const Score alpha,
                                                const Score beta, const int ply) {
    if (beta - alpha > 1 || entry.depth < depth) return std::nullopt;
    const Score score = score_from_tt(entry.score, ply);
    if (entry.bound == Bound::EXACT || (entry.bound == Bound::LOWER && score >= beta) ||
        (entry.bound == Bound::UPPER && score <= alpha))
        return score;
    return std::nullopt;
}

/// Alpha is the one the search of the position started with
void Engine::Impl::store_result(const Position& pos, const Score score, const int depth, const Score alpha,
                                const Score beta, const int ply, const Move best_move) {
    if (!config.use_transposition_table) return;
    const Bound bound = score >= beta ? Bound::LOWER : score > alpha ? Bound::EXACT : Bound::UPPER;
    ttable.store(pos.zobrist_hash, score_to_tt(score, ply), depth, bound, best_move);
}

// ============================================================================
// Quiescence Search - Handle Tactical Positions
// ============================================================================

Score Engine::Impl::quiescence(const Position& pos, Score alpha, const Score beta, const int ply) {
    pv.clear(ply);
    if (should_abort()) return 0;
    ++nodes;
    if (internal::is_insufficient_material(pos)) return 0;  // after a capture
    if (ply >= MAX_PLY) return internal::evaluate(pos, pst);

    Move ttmove;
    if (config.use_transposition_table) {
        if (const std::optional<TTEntry> entry = ttable.lookup(pos.zobrist_hash)) {
            if (const auto score = usable_score(*entry, 0, alpha, beta, ply)) return *score;
            ttmove = entry->best_move;
        }
    }

    const Color us = pos.side_to_move;
    const bool in_check = internal::is_in_check(pos, us);
    // Looking for stalemate everywhere is too slow, so only do it where it is likely
    if (!in_check && !has_pieces(pos, us) && !internal::has_legal_move(pos)) return STALEMATE;

    const Score original_alpha = alpha;
    Score best_score = -INFINITE_SCORE;
    Move best_move;
    MoveList moves;
    if (in_check) {
        // Every reply matters
        internal::generate_pseudo_legal_moves(pos, moves);
    } else {
        // Stand-pat: the side to move can usually do at least as well as doing nothing
        best_score = internal::evaluate(pos, pst);
        if (best_score >= beta) return best_score;
        alpha = std::max(alpha, best_score);
        internal::generate_pseudo_legal_tactical_moves(pos, moves);
    }

    if (config.use_move_ordering) order_moves(moves, pos, ttmove, ply);

    for (const Move move : moves) {
        Position next = pos;
        internal::apply_move(next, move);
        ttable.prefetch(next.zobrist_hash);
        if (internal::is_in_check(next, us)) continue;  // not legal

        const Score score = -quiescence(next, -beta, -alpha, ply + 1);
        if (aborted) return 0;

        if (score > best_score) {
            best_score = score;
            best_move = move;
        }
        alpha = std::max(alpha, score);
        if (alpha >= beta) break;
    }
    // Still untouched only if there was no way out of check
    if (best_score == -INFINITE_SCORE) return -(CHECKMATE - ply);

    store_result(pos, best_score, 0, original_alpha, beta, ply, best_move);
    return best_score;
}

// ============================================================================
// Main Search - Negamax with Alpha-Beta Pruning
// ============================================================================

/// Score of the position after a move, from the perspective of the side that played it
Score Engine::Impl::search_child(const Position& next, const int depth, const Score alpha, const Score beta,
                                 const int ply, const bool after_null) {
    path.push_back(next.zobrist_hash);
    const Score score = -negamax(next, depth, -beta, -alpha, ply + 1, after_null);
    path.pop_back();
    return score;
}

Score Engine::Impl::negamax(const Position& pos, int depth, Score alpha, const Score beta, const int ply,
                            const bool after_null) {
    pv.clear(ply);
    if (should_abort()) return 0;
    if (is_repetition(pos) || internal::is_insufficient_material(pos)) return 0;

    const Color us = pos.side_to_move;
    const bool in_check = internal::is_in_check(pos, us);
    if (pos.halfmove_clock >= 100) return in_check && !internal::has_legal_move(pos) ? -(CHECKMATE - ply) : 0;

    // Do not stop in the middle of a series of checks. The limit keeps long ones from
    // taking over the search.
    if (config.use_selective_search && in_check && ply < 2 * root_depth) ++depth;

    if (ply >= MAX_PLY || (depth <= 0 && config.use_quiescence_search)) return quiescence(pos, alpha, beta, ply);
    ++nodes;
    if (depth <= 0) {
        if (internal::has_legal_move(pos)) return internal::evaluate(pos, pst);
        return in_check ? -(CHECKMATE - ply) : STALEMATE;
    }

    const bool open_window = beta - alpha > 1;
    Move ttmove;
    if (config.use_transposition_table) {
        if (const std::optional<TTEntry> entry = ttable.lookup(pos.zobrist_hash)) {
            if (const auto score = usable_score(*entry, depth, alpha, beta, ply)) return *score;
            ttmove = entry->best_move;
        }
    }

    // Null move: if the position is still too good for the opponent to allow after
    // passing, it would be with a real move as well.
    if (config.use_selective_search && !after_null && !open_window && !in_check && depth >= MIN_SELECTIVE_DEPTH &&
        !is_mate(beta) && has_pieces(pos, us) && internal::evaluate(pos, pst) >= beta) {
        Position next = pos;
        internal::apply_null_move(next);
        const int reduction = 3 + depth / 6;
        const Score score = search_child(next, depth - 1 - reduction, beta - 1, beta, ply, true);
        if (aborted) return 0;
        if (score >= beta) return is_mate(score) ? beta : score;  // a mate after passing proves nothing
    }

    MoveList moves;
    internal::generate_pseudo_legal_moves(pos, moves);
    if (config.use_move_ordering) order_moves(moves, pos, ttmove, ply);

    const bool reduce_late_moves = config.use_selective_search && config.use_move_ordering &&
                                   depth >= MIN_SELECTIVE_DEPTH && !in_check;
    const Score original_alpha = alpha;
    Score best_score = -INFINITE_SCORE;
    Move best_move;
    int move_number = 0;

    for (const Move move : moves) {
        Position next = pos;
        internal::apply_move(next, move);
        ttable.prefetch(next.zobrist_hash);
        if (internal::is_in_check(next, us)) continue;  // not legal
        ++move_number;

        const bool quiet = !move.is_capture() && !move.is_promotion();
        Score score;
        if (move_number == 1) {
            score = search_child(next, depth - 1, alpha, beta, ply);
        } else {
            // Expect the first move to be best: check cheaply that this one is no
            // better, and search it properly only if it is.
            int reduction = 0;
            if (reduce_late_moves && quiet && move_number > 3 && !killers.is_killer(ply, move) &&
                !internal::is_in_check(next, next.side_to_move))
                reduction = std::clamp(late_move_reduction(depth, move_number) - open_window, 0, depth - 2);

            score = search_child(next, depth - 1 - reduction, alpha, alpha + 1, ply);
            if (score > alpha && reduction > 0) score = search_child(next, depth - 1, alpha, alpha + 1, ply);
            if (score > alpha && score < beta) score = search_child(next, depth - 1, alpha, beta, ply);
        }
        if (aborted) return 0;

        if (score > best_score) {
            best_score = score;
            best_move = move;
        }
        if (score > alpha) {
            alpha = score;
            pv.update(ply, move);
        }
        if (alpha >= beta) {
            if (quiet) {
                killers.store(ply, move);
                history.store(move, depth);
            }
            break;
        }
    }
    if (move_number == 0) return in_check ? -(CHECKMATE - ply) : STALEMATE;

    store_result(pos, best_score, depth, original_alpha, beta, ply, best_move);
    return best_score;
}

// ============================================================================
// Iterative Deepening - Progressive Deepening with Time Management
// ============================================================================

/// Search all root moves to one depth and put the best first. The best score is a
/// bound, not exact, if it is outside the window.
/// Returns false if no result could be found because the search was aborted. An
/// abort after the first move, which was best before, still gives a usable result.
bool Engine::Impl::search_root(const Position& root, const int depth, Score alpha, const Score beta,
                               const bool score_all_moves, std::vector<RootMove>& root_moves) {
    std::vector<RootMove> scored = root_moves;
    Score best_score = -INFINITE_SCORE;
    size_t best = 0;
    bool found = false;

    root_depth = depth;
    pv.clear(0);
    for (size_t i = 0; i < scored.size() && best_score < beta; ++i) {
        Position next = root;
        internal::apply_move(next, scored[i].move);
        Score score;
        if (i == 0 || score_all_moves) {
            score = search_child(next, depth - 1, alpha, beta, 0);
        } else {
            score = search_child(next, depth - 1, alpha, alpha + 1, 0);
            if (score > alpha && score < beta) score = search_child(next, depth - 1, alpha, beta, 0);
        }
        if (aborted) break;

        scored[i].score = score;
        if (score > best_score) {
            best_score = score;
            best = i;
        }
        if (score > alpha && best == i) {
            found = true;
            pv.update(0, scored[i].move);
            if (!score_all_moves) alpha = score;
        }
    }
    if (aborted && (!found || score_all_moves)) return false;

    // Best first and the rest in their old order, or everything sorted if all the
    // scores are exact
    std::rotate(scored.begin(), scored.begin() + best, scored.begin() + best + 1);
    if (score_all_moves)
        std::ranges::stable_sort(scored, std::ranges::greater{}, &RootMove::score);
    root_moves = std::move(scored);
    return true;
}

SearchResult Engine::Impl::search(const Board& board, const SearchLimits& limits, const bool score_all_moves,
                                  std::vector<RootMove>& root_moves) {
    if (limits.depth && (*limits.depth < 1 || *limits.depth > MAX_DEPTH))
        throw std::invalid_argument("Search depth must be between 1 and " + std::to_string(MAX_DEPTH));
    if (limits.time && limits.time->count() < 0)
        throw std::invalid_argument("Search time cannot be negative");

    const Clock::time_point start = Clock::now();
    std::optional<std::chrono::milliseconds> time = limits.time;
    if (!limits.depth && !time) time = DEFAULT_SEARCH_TIME;
    if (time) time = std::min<std::chrono::milliseconds>(*time, std::chrono::years(1));  // keep start + time in range

    const auto& game = internal::BoardAccess::impl(board);
    const Position& root = game.position;
    ttable.new_search();
    history = {};
    killers = {};
    path.clear();
    for (const auto& entry : game.history) path.push_back(entry.before.zobrist_hash);
    root_index = path.size();
    path.push_back(root.zobrist_hash);
    nodes = 0;
    aborted = false;
    deadline.reset();
    stop_requested = false;
    stop_token = limits.stop;

    SearchResult result;
    MoveList moves;
    internal::generate_legal_moves(root, moves);
    if (moves.empty()) {
        result.score = internal::is_in_check(root, root.side_to_move) ? -CHECKMATE : STALEMATE;
        return result;
    }
    if (config.use_move_ordering) order_moves(moves, root, Move(), 0);

    root_moves.clear();
    for (const Move move : moves) root_moves.push_back({move});

    // Something to return even if the search is stopped before finishing depth 1
    result.best_move = moves[0];
    result.score = internal::evaluate(root, pst);
    result.pv = {moves[0]};

    const int max_depth = limits.depth.value_or(MAX_DEPTH);
    for (int depth = 1; depth <= max_depth; ++depth) {
        // Expect about the same score as before: a narrow window is faster to search,
        // but has to be widened whenever the score falls outside.
        Score window = INFINITE_SCORE;
        if (depth >= ASPIRATION_DEPTH && config.use_selective_search && !score_all_moves && !is_mate(result.score))
            window = ASPIRATION_WINDOW;
        Score alpha = std::max(result.score - window, -INFINITE_SCORE);
        Score beta = std::min(result.score + window, INFINITE_SCORE);

        bool found = false;
        while (search_root(root, depth, alpha, beta, score_all_moves, root_moves)) {
            const Score score = root_moves[0].score;
            found = score > alpha;
            if (aborted || (score > alpha && score < beta)) break;
            window = window > 400 ? INFINITE_SCORE : window * 4;
            if (score <= alpha) alpha = std::max(score - window, -INFINITE_SCORE);
            else beta = std::min(score + window, INFINITE_SCORE);
        }
        if (found) {
            result.best_move = root_moves[0].move;
            result.score = root_moves[0].score;
            result.pv = pv.root_line();
            // Empty if a wider search was stopped before it got through its first move
            if (result.pv.empty()) result.pv = {root_moves[0].move};
        }
        if (aborted) break;

        result.depth = depth;
        result.nodes_searched = nodes;
        result.search_time = std::chrono::duration<double>(Clock::now() - start).count();

        if (config.on_iteration_complete) config.on_iteration_complete(result);
        if (progress_callback) progress_callback(depth, nodes);

        if (time) {
            deadline = start + *time;
            if (Clock::now() >= *deadline) break;
        }
    }

    result.nodes_searched = nodes;
    result.search_time = std::chrono::duration<double>(Clock::now() - start).count();
    return result;
}

// ============================================================================
// Engine Implementation
// ============================================================================

Engine::Engine() : Engine(SearchConfig{}) {}

Engine::Engine(const SearchConfig& config) : impl(std::make_unique<Impl>(config)) {}

Engine::~Engine() = default;

Engine::Engine(Engine&& other) noexcept = default;

Engine& Engine::operator=(Engine&& other) noexcept = default;

void Engine::set_config(const SearchConfig& config) {
    if (config.tt_size_mb != impl->config.tt_size_mb) impl->ttable.resize(config.tt_size_mb);
    impl->config = config;
}

SearchConfig Engine::get_config() const {
    return impl->config;
}

void Engine::set_tt_size(const int mb) {
    impl->ttable.resize(mb);
    impl->config.tt_size_mb = mb;
}

void Engine::clear_cache() {
    impl->ttable.clear();
}

SearchResult Engine::find_best_move(const Board& board, const SearchLimits& limits) {
    std::vector<RootMove> root_moves;
    return impl->search(board, limits, false, root_moves);
}

Score Engine::evaluate(const Board& board) const {
    return internal::evaluate(internal::BoardAccess::position(board), impl->pst);
}

std::vector<Move> Engine::get_principal_variation(const Board& board, const int depth) {
    return find_best_move(board, {.depth = depth}).pv;
}

MoveList Engine::get_ranked_moves(const Board& board) const {
    const Position& pos = internal::BoardAccess::position(board);
    MoveList moves;
    internal::generate_legal_moves(pos, moves);

    const std::optional<TTEntry> entry = impl->ttable.lookup(pos.zobrist_hash);
    impl->order_moves(moves, pos, entry ? entry->best_move : Move(), 0);
    return moves;
}

Engine::Analysis Engine::analyze(const Board& board, const int depth) {
    std::vector<RootMove> root_moves;
    const SearchResult result = impl->search(board, {.depth = depth}, true, root_moves);

    Analysis analysis;
    analysis.best_move = result.best_move;
    analysis.pv = result.pv;
    analysis.score = result.score;
    analysis.depth = result.depth;
    for (const auto& [move, score] : root_moves) analysis.move_scores.emplace_back(move, score);
    return analysis;
}

void Engine::set_progress_callback(const std::function<void(int depth, uint64_t nodes)>& callback) {
    impl->progress_callback = callback;
}

void Engine::stop_search() {
    impl->stop_requested = true;
}

}  // namespace chess
