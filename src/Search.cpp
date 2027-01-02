#include "chess/Search.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <stdexcept>
#include <string>

#include "chess/PieceSquareTables.hpp"
#include "internal/BoardImpl.hpp"
#include "internal/CorrectionHistory.hpp"
#include "internal/EvalWeights.hpp"
#include "internal/Evaluation.hpp"
#include "internal/Exchange.hpp"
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

// Move ordering: hash move, captures and promotions, killers, history, then captures
// that lose material, which are the only ones with a negative score this low
constexpr int TT_MOVE_SCORE = 1'000'000;
constexpr int LOSING_SCORE = -500'000;
constexpr int TACTICAL_SCORE = 500'000;
constexpr int KILLER_SCORE = 90'000;
constexpr int MAX_HISTORY_SCORE = 16'384;

// A move this much better or worse than average is searched one ply more or less deep
constexpr int HISTORY_PER_REDUCTION = 8'000;

// How a capture has done moves it by up to two pawns in the value of what it takes, which
// counts ten times
constexpr int HISTORY_PER_CAPTURE_POINT = 8;

// Half the width of the score window that a new depth starts with, and the first
// depth that uses one
constexpr Score ASPIRATION_WINDOW = 25;
constexpr int ASPIRATION_DEPTH = 5;

// Selective search leaves shallow searches alone
constexpr int MIN_SELECTIVE_DEPTH = 3;

// Without a move from an earlier search to try first, a search this deep is slow. One
// that is less deep finds such a move for the next time.
constexpr int MIN_DEPTH_WITHOUT_MOVE = 4;

// From this depth on, check whether the best known move is the only good one
constexpr int MIN_SINGULAR_DEPTH = 7;

// It is by far the only good one if all others are at least this much worse
constexpr Score FAR_WORSE = 20;

// From this depth on, see whether a capture is so good that a shallower search settles it.
// It has to come out this much better than needed.
constexpr int MIN_PROBCUT_DEPTH = 5;
constexpr int PROBCUT_REDUCTION = 4;
constexpr Score PROBCUT_MARGIN = 180;

/// How many plies less to search the n-th move. Good moves tend to come first.
int late_move_reduction(const int depth, const int move_number) {
    static const auto table = [] {
        std::array<std::array<int8_t, 64>, MAX_PLY + 1> t{};
        for (int d = 1; d <= MAX_PLY; ++d)
            for (int n = 1; n < 64; ++n)
                t[d][n] = (int8_t)(1.0 + std::log(d) * std::log(n) / 1.9);
        return t;
    }();
    return table[std::min(depth, MAX_PLY)][std::min(move_number, 63)];
}

// Close to the end of a line, a position this far (per ply) above or below what matters
// is not worth a full search
constexpr int MAX_PRUNING_DEPTH = 6;
constexpr Score PRUNING_MARGIN = 80;

// What a capture may gain in position on top of the piece it takes
constexpr Score CAPTURE_MARGIN = 150;

// Of the captures that lose more than this, only one in 500 turns out to be good, however
// deep it is searched. Of those that lose less than a pawn, one in 30 does.
constexpr Score HOPELESS_LOSS = 200;
constexpr int MAX_HOPELESS_DEPTH = 8;

// Late quiet moves with a record this good are searched all the same: 1 to 3% of them are
// good enough, ten times as many as of the others
constexpr int GOOD_RECORD = 4'000;

/// After this many moves without success, the remaining quiet ones are skipped. Skipping
/// twice as early only pays off where the position is not getting better.
constexpr int late_move_limit(const int depth, const bool improving) {
    return (3 + depth * depth) / (improving ? 1 : 2);
}

/// Does a side have anything besides its king and pawns? If not, it may be in
/// zugzwang, where every move makes things worse and passing would be better.
bool has_pieces(const Position& pos, const Color color) {
    const auto& pieces = pos.pieces[(int)color];
    return pos.occupancy[(int)color] != (pieces[(int)PieceType::PAWN] | pieces[(int)PieceType::KING]);
}

/// Tells which pseudo-legal moves leave the own king in check. Most need no look at the
/// board: only the king, pinned pieces and pawns that take en passant can expose it. Out of
/// check, only legal ones are generated.
class LegalityCheck {
public:
    LegalityCheck(const Position& pos, const bool in_check)
        : us(pos.side_to_move), in_check(in_check),
          suspects(in_check ? 0 : internal::pinned_pieces(pos, us) | pos.pieces[(int)us][(int)PieceType::KING]) {}

    [[nodiscard]] bool plainly_legal(const Move move) const {
        return in_check || (!internal::get_bit(suspects, move.from()) && !move.is_en_passant());
    }

    [[nodiscard]] bool legal(const Move move, const Position& next) const {
        return plainly_legal(move) || !internal::is_in_check(next, us);
    }

private:
    Color us;
    bool in_check;  // then only legal moves are generated
    internal::Bitboard suspects;
};

/// The piece taken by a capture
PieceType captured_type(const Position& pos, const Move capture) {
    if (capture.is_en_passant()) return PieceType::PAWN;
    return get_piece_type(internal::piece_at(pos, capture.to()));
}

/// How well quiet moves have done elsewhere in the search, from -MAX to MAX
class HistoryHeuristic {
private:
    std::array<std::array<std::array<int16_t, 64>, 64>, 2> history{};  // [color][from][to]

public:
    void add(const Color color, const Move m, const int bonus) {
        int16_t& score = history[(int)color][(int)m.from()][(int)m.to()];
        // Pulls less the closer the score is to the limit, so it can never pass it
        score = (int16_t)(score + bonus - score * std::abs(bonus) / MAX_HISTORY_SCORE);
    }

    /// Older experience counts less
    void age() {
        for (auto& color : history)
            for (auto& from : color)
                for (int16_t& score : from) score /= 2;
    }

    [[nodiscard]] int get_score(const Color color, const Move m) const {
        return history[(int)color][(int)m.from()][(int)m.to()];
    }
};

/// How well a quiet move does as a follow-up to an earlier move, by either side
class ContinuationHistory {
public:
    static constexpr int NONE = -1;

    /// Number for a piece going to a square, which is what follow-ups are remembered for
    static int index(const Piece piece, const Square to) { return (int)piece * 64 + (int)to; }

    void clear() { std::ranges::fill(scores, 0); }

    /// Older experience counts less
    void age() {
        for (int16_t& score : scores) score /= 2;
    }

    void add(const int earlier, const int move, const int bonus) {
        if (earlier == NONE) return;
        int16_t& score = scores[earlier * SIZE + move];
        score = (int16_t)(score + bonus - score * std::abs(bonus) / MAX_HISTORY_SCORE);
    }

    /// The scores of all follow-ups to one earlier move, by index()
    [[nodiscard]] const int16_t* after(const int earlier) const {
        static constexpr std::array<int16_t, SIZE> NOTHING{};
        return earlier == NONE ? NOTHING.data() : &scores[earlier * SIZE];
    }

private:
    static constexpr int SIZE = 12 * 64;
    std::vector<int16_t> scores = std::vector<int16_t>(SIZE * SIZE);
};

/// How well captures have done: by the piece that takes, where, and what it takes
class CaptureHistory {
public:
    void clear() { scores = {}; }

    /// Older experience counts less
    void age() {
        for (auto& piece : scores)
            for (auto& square : piece)
                for (int16_t& score : square) score /= 2;
    }

    void add(const Piece piece, const Square to, const PieceType taken, const int bonus) {
        int16_t& score = scores[(int)piece][(int)to][(int)taken];
        score = (int16_t)(score + bonus - score * std::abs(bonus) / MAX_HISTORY_SCORE);
    }

    [[nodiscard]] int get(const Piece piece, const Square to, const PieceType taken) const {
        return scores[(int)piece][(int)to][(int)taken];
    }

private:
    std::array<std::array<std::array<int16_t, 6>, 64>, 12> scores{};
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

    [[nodiscard]] std::array<Move, 2> at(const int ply) const { return killers[ply]; }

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

/// What to expect from a position: its evaluation, or the score of an earlier search where
/// that says that the evaluation is too high or too low
Score better_estimate(const Score evaluation, const std::optional<TTEntry>& entry, const int ply) {
    if (!entry) return evaluation;
    const Score score = score_from_tt(entry->score, ply);
    if (is_mate(score)) return evaluation;
    const Bound telling = score > evaluation ? Bound::LOWER : Bound::UPPER;
    return entry->bound == Bound::EXACT || entry->bound == telling ? score : evaluation;
}

/// Decides after every completed depth whether the search has done enough, when it was
/// given a target time
class TimeManager {
public:
    TimeManager(const std::chrono::milliseconds target, const size_t legal_moves)
        : target(std::chrono::duration<double>(target).count()), only_move(legal_moves == 1) {}

    /// best_share is the part of the last depth's work that went into the best move
    bool enough(const SearchResult& result, const double best_share) {
        if (only_move) return true;
        // Searching deeper cannot improve on a mate that is within the searched depth
        if (is_mate(result.score) && CHECKMATE - std::abs(result.score) <= result.depth) return true;

        stable_depths = result.best_move == best_move ? stable_depths + 1 : 0;
        double share = MAX_SHARE - SHARE_PER_STABLE_DEPTH * std::min(stable_depths, MAX_STABLE_DEPTHS);
        if (result.depth > 1 && result.score < score - SCORE_DROP) share *= DROP_FACTOR;
        share *= std::clamp(EFFORT_BASE - EFFORT_SLOPE * best_share, MIN_EFFORT_FACTOR, MAX_EFFORT_FACTOR);
        best_move = result.best_move;
        score = result.score;
        return result.search_time >= target * share;
    }

private:
    // The next depth usually takes longer than all before it, so the search has to stop
    // well before the target to meet it on average
    static constexpr double MAX_SHARE = 1.1;
    static constexpr double SHARE_PER_STABLE_DEPTH = 0.12;
    static constexpr int MAX_STABLE_DEPTHS = 6;
    static constexpr Score SCORE_DROP = 25;
    static constexpr double DROP_FACTOR = 1.5;

    // If most of the work goes into one move, the others are easy to refute and the choice
    // is clear. If not, several moves are close and more time may change the choice.
    static constexpr double EFFORT_BASE = 2.0;
    static constexpr double EFFORT_SLOPE = 1.5;
    static constexpr double MIN_EFFORT_FACTOR = 0.5;
    static constexpr double MAX_EFFORT_FACTOR = 1.6;

    double target;  // seconds
    bool only_move;
    std::optional<Move> best_move;
    Score score = 0;
    int stable_depths = 0;
};

/// Remembers evaluations, because the search often comes back to the same position
class EvaluationCache {
public:
    template <typename Evaluate>
    Score get(const Hash hash, const Evaluate& evaluate) {
        Entry& entry = entries[hash % SIZE];
        if (entry.hash != hash) entry = {hash, evaluate()};
        return entry.score;
    }

private:
    static constexpr size_t SIZE = 1 << 15;
    struct Entry {
        Hash hash = 0;
        Score score = 0;
    };
    std::vector<Entry> entries = std::vector<Entry>(SIZE);
};

struct RootMove {
    Move move;
    Score score = 0;
    uint64_t nodes = 0;  // spent on this move at the current depth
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

    /// Forget what earlier searches learned about moves
    void forget() {
        history = {};
        continuations.clear();
        captures.clear();
        corrections.clear();
    }

    /// Put moves in the order in which they are searched
    void order_moves(MoveList& moves, const Position& pos, Move ttmove, int ply) const;

private:
    class MovePicker;

    // State of the current search
    EvaluationCache evaluations;
    internal::PawnCache pawns;
    HistoryHeuristic history;
    ContinuationHistory continuations;
    CaptureHistory captures;
    internal::CorrectionHistory corrections;
    KillerMoves killers;
    PrincipalVariation pv;
    std::vector<Hash> path;      // hashes of the game so far and the line being searched
    size_t root_index = 0;       // where the searched line starts in path
    int root_depth = 0;          // depth of the current iteration

    /// What is known about every position on the line being searched
    struct Ply {
        Score static_score = -INFINITE_SCORE;  // lowest possible when in check
        int played = -1;                       // the move being searched, see ContinuationHistory
        bool sound = false;                    // it does not lose material; only known if it gives check
    };
    std::array<Ply, MAX_PLY + 1> line;
    uint64_t nodes = 0;
    bool aborted = false;
    std::stop_token stop_token;
    std::optional<Clock::time_point> deadline;  // only set once depth 1 is complete
    uint64_t node_limit = UINT64_MAX;           // likewise

    bool should_abort();
    Score static_evaluation(const Position& pos) {
        return evaluations.get(pos.zobrist_hash, [&] { return internal::evaluate(pos, pawns); });
    }
    bool is_repetition(const Position& pos) const;
    bool search_root(const Position& root, int depth, Score alpha, Score beta, bool score_all_moves,
                     std::vector<RootMove>& root_moves);
    /// expect_cut: one good move is expected to refute this position, see negamax
    Score search_child(const Position& next, int depth, Score alpha, Score beta, int ply, bool in_check,
                       bool expect_cut, bool after_null = false);
    Score negamax(const Position& pos, int depth, Score alpha, Score beta, int ply, bool in_check, bool expect_cut,
                  bool after_null, Move excluded = Move());
    Score quiescence(const Position& pos, Score alpha, Score beta, int ply, bool in_check);
    Score captured_value(const Position& pos, Move capture) const;
    /// What followed well on the last two moves, looked up once for all quiet moves
    struct FollowUps {
        const int16_t* to_last;
        const int16_t* to_own;
    };
    FollowUps follow_ups(int ply) const {
        const int last = ply >= 1 ? line[ply - 1].played : ContinuationHistory::NONE;
        const int own = ply >= 2 ? line[ply - 2].played : ContinuationHistory::NONE;
        return {continuations.after(last), continuations.after(own)};
    }

    /// The two moves that led to this ply, for the correction history
    int last_moves(int ply) const {
        if (ply < 2) return internal::CorrectionHistory::UNKNOWN;
        return internal::CorrectionHistory::moves_key(line[ply - 2].played, line[ply - 1].played);
    }

    int move_score(Move move, const Position& pos, Move ttmove, int ply, const FollowUps& follow_ups) const;
    int quiet_score(Move move, const Position& pos, const FollowUps& follow_ups) const;
    void reward(Move best, const MoveList& tried, const Position& pos, int depth, int ply);
    void reward_captures(Move best, const MoveList& tried, const Position& pos, int depth);
    static std::optional<Score> usable_score(const TTEntry& entry, int depth, Score alpha, Score beta, int ply);
    void store_result(const Position& pos, Score score, int depth, Score alpha, Score beta, int ply, Move best_move);
};

// ============================================================================
// Move Ordering - Critical for Alpha-Beta Efficiency
// ============================================================================

/// Hands out moves best first. It looks for the best one each time instead of sorting
/// them all, because the search often stops after one or two.
class Engine::Impl::MovePicker {
public:
    /// The hash move comes first; without move ordering, moves come as they were generated
    MovePicker(const Impl& engine, MoveList& moves, const Position& pos, const Move ttmove, const int ply)
        : moves(moves), count(moves.size()), ordered(engine.config.use_move_ordering) {
        if (!ordered) return;
        const FollowUps follow_ups = engine.follow_ups(ply);
        // Equally good moves keep their order, thanks to the low bits
        const size_t size = moves.size();
        const auto [killer, other_killer] = engine.killers.at(ply);
        for (size_t i = 0; i < size; ++i) {
            const Move move = moves[i];
            const bool plain = !move.is_capture() && !move.is_promotion() && move != ttmove && move != killer &&
                               move != other_killer;
            const int score = plain ? engine.quiet_score(move, pos, follow_ups)
                                    : engine.move_score(move, pos, ttmove, ply, follow_ups);
            scores[i] = score * 256 + (255 - (int)i);
        }
    }

    std::optional<Move> next() {
        if (taken == count) return std::nullopt;
        const auto first = moves.begin() + taken;
        if (ordered) {
            const auto best = std::max_element(scores.begin() + taken, scores.begin() + count) - scores.begin();
            std::swap(scores[taken], scores[best]);
            std::iter_swap(first, moves.begin() + best);
        }
        ++taken;
        return *first;
    }

    /// Forget those of the moves still to come for which this is true
    template <typename Condition>
    void drop(const Condition& unwanted) {
        size_t kept = taken;
        for (size_t i = taken; i < count; ++i) {
            if (unwanted(moves.begin()[i])) continue;
            moves.begin()[kept] = moves.begin()[i];
            scores[kept++] = scores[i];
        }
        count = kept;
    }

    /// Is the move handed out last a capture that loses material? So are all after it.
    [[nodiscard]] bool losing() const { return ordered && scores[taken - 1] < LOSING_SCORE / 2 * 256; }

private:
    MoveList& moves;
    std::array<int, 256> scores;  // only filled as far as there are moves
    size_t taken = 0;
    size_t count;
    bool ordered;
};

void Engine::Impl::order_moves(MoveList& moves, const Position& pos, const Move ttmove, const int ply) const {
    MovePicker picker(*this, moves, pos, ttmove, ply);
    while (picker.next()) {}  // leaves the moves in order
}

int Engine::Impl::move_score(const Move move, const Position& pos, const Move ttmove, const int ply,
                             const FollowUps& follow_ups) const {
    if (move == ttmove) return TT_MOVE_SCORE;

    if (move.is_capture() || move.is_promotion()) {
        // MVV/LVA: most valuable victim first, then least valuable attacker
        int score = TACTICAL_SCORE;
        if (move.is_capture()) {
            const PieceType victim = captured_type(pos, move);
            const Piece piece = internal::piece_at(pos, move.from());
            const PieceType attacker = get_piece_type(piece);
            score += PIECE_VALUES[(int)victim] * 10 - PIECE_VALUES[(int)attacker] +
                     captures.get(piece, move.to(), victim) / HISTORY_PER_CAPTURE_POINT;
            // Taking something at least as valuable can never lose material
            if (PIECE_VALUES[(int)attacker] > PIECE_VALUES[(int)victim] && internal::exchange_score(pos, move) < 0)
                score += LOSING_SCORE - TACTICAL_SCORE;
        }
        if (move.is_promotion()) score += PIECE_VALUES[(int)move.promotion()] * 10;
        return score;
    }

    if (killers.is_killer(ply, move)) return KILLER_SCORE;
    return quiet_score(move, pos, follow_ups);
}

/// How well a quiet move has done so far: anywhere, as a reply to the last move, and as a
/// follow-up to the own move before that
int Engine::Impl::quiet_score(const Move move, const Position& pos, const FollowUps& follow_ups) const {
    const int index = ContinuationHistory::index(internal::piece_at(pos, move.from()), move.to());
    return history.get_score(pos.side_to_move, move) + follow_ups.to_last[index] + follow_ups.to_own[index];
}

/// One quiet move was good enough, while those tried before it were not
void Engine::Impl::reward(const Move best, const MoveList& tried, const Position& pos, const int depth, const int ply) {
    const int bonus = std::min(16 * depth * depth, 1200);
    const auto add = [&](const Move move, const int amount) {
        const int index = ContinuationHistory::index(internal::piece_at(pos, move.from()), move.to());
        history.add(pos.side_to_move, move, amount);
        if (ply >= 1) continuations.add(line[ply - 1].played, index, amount);
        if (ply >= 2) continuations.add(line[ply - 2].played, index, amount);
    };
    add(best, bonus);
    for (const Move move : tried) add(move, -bonus);
}

/// The best move was good enough, while the captures tried before it were not
void Engine::Impl::reward_captures(const Move best, const MoveList& tried, const Position& pos, const int depth) {
    const int bonus = std::min(16 * depth * depth, 1200);
    const auto add = [&](const Move move, const int amount) {
        captures.add(internal::piece_at(pos, move.from()), move.to(), captured_type(pos, move), amount);
    };
    if (best.is_capture()) add(best, bonus);
    for (const Move move : tried) add(move, -bonus);
}

// ============================================================================
// Search Control
// ============================================================================

bool Engine::Impl::should_abort() {
    if (aborted) return true;
    if (stop_requested.load(std::memory_order_relaxed) || stop_token.stop_requested())
        aborted = true;
    else if (nodes >= node_limit || (deadline && nodes % 1024 == 0 && Clock::now() >= *deadline))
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

/// At most what the evaluation gives for the piece that is taken, which is not the same as
/// PIECE_VALUES: a rook in the endgame is worth half as much again
Score Engine::Impl::captured_value(const Position& pos, const Move capture) const {
    const PieceType type = captured_type(pos, capture);
    const Color them = opposite(pos.side_to_move);
    const internal::Term material = internal::MATERIAL[(int)type];
    return std::max(material.mg + pst.get_midgame_value(type, capture.to(), them),
                    material.eg + pst.get_endgame_value(type, capture.to(), them));
}

Score Engine::Impl::quiescence(const Position& pos, Score alpha, const Score beta, const int ply, const bool in_check) {
    pv.clear(ply);
    if (should_abort()) return 0;
    ++nodes;
    if (internal::is_insufficient_material(pos)) return 0;  // after a capture
    if (ply >= MAX_PLY) return static_evaluation(pos);

    line[ply].played = ContinuationHistory::NONE;  // not kept track of here
    Move ttmove;
    std::optional<TTEntry> entry;
    if (config.use_transposition_table) {
        entry = ttable.lookup(pos.zobrist_hash);
        if (entry) {
            if (const auto score = usable_score(*entry, 0, alpha, beta, ply)) return *score;
            ttmove = entry->best_move;
        }
    }

    const Color us = pos.side_to_move;
    // Looking for stalemate everywhere is too slow, so only do it where it is likely
    if (!in_check && !has_pieces(pos, us) && !internal::has_legal_move(pos)) return STALEMATE;

    const Score original_alpha = alpha;
    Score best_score = -INFINITE_SCORE;
    Score stand_pat = 0;
    Move best_move;
    MoveList moves;
    if (in_check) {
        // Every reply matters
        internal::generate_evasions(pos, moves);
    } else {
        // Stand-pat: the side to move can usually do at least as well as doing nothing
        best_score = better_estimate(corrections.correct(pos, static_evaluation(pos), last_moves(ply)), entry, ply);
        stand_pat = best_score;
        if (best_score >= beta) return best_score;
        alpha = std::max(alpha, best_score);
        internal::generate_pseudo_legal_tactical_moves(pos, moves);
    }

    MovePicker picker(*this, moves, pos, ttmove, ply);
    const LegalityCheck check(pos, in_check);
    while (const std::optional<Move> picked = picker.next()) {
        const Move move = *picked;
        if (!in_check && config.use_selective_search) {
            if (picker.losing()) break;
            // Not even winning the piece for free would be enough
            const Score within_reach = stand_pat + captured_value(pos, move) + CAPTURE_MARGIN;
            if (!move.is_promotion() && within_reach <= alpha) {
                best_score = std::max(best_score, within_reach);  // see negamax
                continue;
            }
        }

        Position next = pos;
        internal::apply_move(next, move);
        ttable.prefetch(next.zobrist_hash);
        if (!check.legal(move, next)) continue;

        const Score score = -quiescence(next, -beta, -alpha, ply + 1, internal::is_in_check(next, next.side_to_move));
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

/// Score of the position after a move, from the perspective of the side that played it.
/// in_check says whether the move gives check.
Score Engine::Impl::search_child(const Position& next, const int depth, const Score alpha, const Score beta,
                                 const int ply, const bool in_check, const bool expect_cut,
                                 const bool after_null) {
    path.push_back(next.zobrist_hash);
    const Score score = -negamax(next, depth, -beta, -alpha, ply + 1, in_check, expect_cut, after_null);
    path.pop_back();
    return score;
}

Score Engine::Impl::negamax(const Position& pos, int depth, Score alpha, const Score beta, const int ply,
                            const bool in_check, const bool expect_cut, const bool after_null, const Move excluded) {
    pv.clear(ply);
    if (should_abort()) return 0;
    if (is_repetition(pos) || internal::is_insufficient_material(pos)) return 0;

    const Color us = pos.side_to_move;
    if (pos.halfmove_clock >= 100) return in_check && !internal::has_legal_move(pos) ? -(CHECKMATE - ply) : 0;

    // Do not stop in the middle of an attack: look deeper after a check that leaves a single way
    // out, or few and does not lose material. The limit keeps long series of checks from taking
    // over the search.
    MoveList moves;
    if (in_check) internal::generate_evasions(pos, moves);
    if (config.use_selective_search && in_check && ply < 2 * root_depth) {
        const size_t ways_out = moves.size();
        if (ways_out <= 1 || (ways_out <= 3 && ply > 0 && line[ply - 1].sound)) ++depth;
    }

    if (ply >= MAX_PLY || (depth <= 0 && config.use_quiescence_search))
        return quiescence(pos, alpha, beta, ply, in_check);
    ++nodes;
    if (depth <= 0) {
        if (internal::has_legal_move(pos)) return static_evaluation(pos);
        return in_check ? -(CHECKMATE - ply) : STALEMATE;
    }

    const bool open_window = beta - alpha > 1;
    Move ttmove;
    std::optional<TTEntry> entry;
    if (config.use_transposition_table && excluded == Move()) {
        entry = ttable.lookup(pos.zobrist_hash);
        if (entry) {
            if (const auto score = usable_score(*entry, depth, alpha, beta, ply)) return *score;
            ttmove = entry->best_move;
        }
    }

    const bool selective = config.use_selective_search && !open_window && !in_check && !is_mate(beta);
    const Score evaluation = in_check ? 0 : static_evaluation(pos);
    const Score static_score = in_check ? 0 : corrections.correct(pos, evaluation, last_moves(ply));

    // Is this side better off than before its last move? Then its good moves are more
    // likely to work, and it deserves a closer look.
    line[ply].static_score = in_check ? -INFINITE_SCORE : static_score;
    const bool improving = !in_check && ply >= 2 && static_score > line[ply - 2].static_score;

    // So far ahead that the opponent will not allow this position
    const Score estimate = in_check ? 0 : better_estimate(static_score, entry, ply);
    if (selective && depth <= MAX_PRUNING_DEPTH && estimate - PRUNING_MARGIN * (depth - improving) >= beta)
        return estimate;

    // Null move: if the position is still too good for the opponent to allow after
    // passing, it would be with a real move as well.
    if (selective && !after_null && depth >= MIN_SELECTIVE_DEPTH && has_pieces(pos, us) && estimate >= beta) {
        Position next = pos;
        internal::apply_null_move(next);
        line[ply].played = ContinuationHistory::NONE;
        const int reduction = 3 + depth / 6;
        const Score score = search_child(next, depth - 1 - reduction, beta - 1, beta, ply, false, false, true);
        if (aborted) return 0;
        if (score >= beta) return is_mate(score) ? beta : score;  // a mate after passing proves nothing
    }

    if (config.use_selective_search && depth >= MIN_DEPTH_WITHOUT_MOVE && ttmove == Move() && excluded == Move())
        --depth;

    // If a capture comes out far too good for the opponent in a shallower search, a deeper one
    // would hardly change that
    const Score more_than_needed = beta + PROBCUT_MARGIN;
    const bool known_to_fail = entry && entry->depth >= depth - PROBCUT_REDUCTION + 1 &&
                               score_from_tt(entry->score, ply) < more_than_needed;
    if (selective && depth >= MIN_PROBCUT_DEPTH && excluded == Move() && !known_to_fail) {
        MoveList captures;
        internal::generate_pseudo_legal_tactical_moves(pos, captures);
        MovePicker picker(*this, captures, pos, ttmove, ply);
        const LegalityCheck check(pos, in_check);
        while (const std::optional<Move> move = picker.next()) {
            if (picker.losing()) break;
            if (static_score + internal::exchange_score(pos, *move) < more_than_needed) continue;
            Position next = pos;
            internal::apply_move(next, *move);
            ttable.prefetch(next.zobrist_hash);
            if (!check.legal(*move, next)) continue;
            line[ply].played = ContinuationHistory::index(internal::piece_at(pos, move->from()), move->to());

            const bool gives_check = internal::is_in_check(next, next.side_to_move);
            Score score = -quiescence(next, -more_than_needed, -more_than_needed + 1, ply + 1, gives_check);
            if (!aborted && score >= more_than_needed)
                score = search_child(next, depth - PROBCUT_REDUCTION, more_than_needed - 1, more_than_needed, ply,
                                     gives_check, !expect_cut);
            if (aborted) return 0;
            if (score >= more_than_needed) {
                store_result(pos, score, depth - PROBCUT_REDUCTION + 1, more_than_needed - 1, more_than_needed, ply,
                             *move);
                return score;
            }
        }
        pv.clear(ply);
    }

    // Is the best known move the only good one? Then everything depends on it, so search
    // it deeper. To find out, search the others less deep and see if any comes close.
    int extension = 0;
    if (config.use_selective_search && depth >= MIN_SINGULAR_DEPTH && ttmove != Move() && ply < 2 * root_depth &&
        entry->depth >= depth - 3 && entry->bound != Bound::UPPER) {
        const Score known = score_from_tt(entry->score, ply);
        if (!is_mate(known)) {
            const Score close = known - 2 * depth;
            const Score others =
                negamax(pos, (depth - 1) / 2, close - 1, close, ply, in_check, expect_cut, true, ttmove);
            if (aborted) return 0;
            pv.clear(ply);  // of what that search left there
            if (others < close) extension = !open_window && others < close - FAR_WORSE ? 2 : 1;
            else if (close >= beta && !open_window) return close;  // several moves are too good for the opponent
            else if (known >= beta || expect_cut) extension = -1;  // others are about as good, so less depends on it
        }
    }

    if (!in_check) internal::generate_pseudo_legal_moves(pos, moves);
    MovePicker picker(*this, moves, pos, ttmove, ply);
    const LegalityCheck check(pos, in_check);
    const internal::CheckSquares check_squares(pos);

    const bool reduce_late_moves = config.use_selective_search && config.use_move_ordering &&
                                   depth >= MIN_SELECTIVE_DEPTH && !in_check;
    const Score original_alpha = alpha;
    Score best_score = -INFINITE_SCORE;
    Move best_move;
    int move_number = 0;
    bool quiets_dropped = false;
    MoveList tried, tried_captures;  // moves that were not good enough

    while (const std::optional<Move> picked = picker.next()) {
        const Move move = *picked;
        if (move == excluded) continue;
        const bool quiet = !move.is_capture() && !move.is_promotion();
        const auto skip = [&](const bool gives_check) {
            if (!selective || gives_check || move_number == 1 || is_mate(best_score)) return false;
            // Quiet moves that come late, or that cannot make up for being far behind
            const bool late = move_number > late_move_limit(depth, improving) &&
                              (!quiet || quiet_score(move, pos, follow_ups(ply)) < GOOD_RECORD);
            const Score within_reach = static_score + PRUNING_MARGIN * (depth + 1);
            const bool far_behind = within_reach <= alpha;
            if (quiet && depth <= MAX_PRUNING_DEPTH && (late || far_behind)) {
                // The position may still be worth that much, so do not remember it as worse
                if (far_behind) best_score = std::max(best_score, within_reach);
                return true;
            }
            return picker.losing() && depth <= MAX_HOPELESS_DEPTH &&
                   internal::exchange_score(pos, move) < -HOPELESS_LOSS;
        };

        const int played = ContinuationHistory::index(internal::piece_at(pos, move.from()), move.to());
        // Most moves can be judged before they are played, which saves playing those to skip
        const std::optional<bool> foreseen =
            check.plainly_legal(move) ? check_squares.gives_check(pos, move) : std::nullopt;
        if (foreseen) {
            ++move_number;
            line[ply].played = played;
            if (skip(*foreseen)) {
                // The other quiet moves come even later, so they would all be skipped as well. Only
                // killers come before others that may have a better record.
                if (quiet && !quiets_dropped && !killers.is_killer(ply, move)) {
                    quiets_dropped = true;
                    picker.drop([&](const Move other) {
                        return !other.is_capture() && !other.is_promotion() && check.plainly_legal(other) &&
                               check_squares.gives_check(pos, other) == false;
                    });
                }
                continue;
            }
        }
        Position next = pos;
        internal::apply_move(next, move);
        ttable.prefetch(next.zobrist_hash);
        if (!foreseen) {
            if (!check.legal(move, next)) continue;
            ++move_number;
            line[ply].played = played;
        }
        const bool gives_check = foreseen ? *foreseen : internal::is_in_check(next, next.side_to_move);
        if (!foreseen && skip(gives_check)) continue;

        if (gives_check) line[ply].sound = internal::exchange_score(pos, move) >= 0;

        Score score;
        if (move_number == 1) {
            // If this move refutes the position, all replies to it have to fail, and the other way round
            score = search_child(next, depth - 1 + (move == ttmove ? extension : 0), alpha, beta, ply, gives_check,
                                 !open_window && !expect_cut);
        } else {
            // Expect the first move to be best: check cheaply that this one is no
            // better, and search it properly only if it is.
            int reduction = 0;
            if (reduce_late_moves && quiet && move_number > 3 && !killers.is_killer(ply, move) && !gives_check)
                reduction = std::clamp(late_move_reduction(depth, move_number) - open_window - improving
                                           + 2 * expect_cut
                                           - quiet_score(move, pos, follow_ups(ply)) / HISTORY_PER_REDUCTION,
                                       0, depth - 2);

            score = search_child(next, depth - 1 - reduction, alpha, alpha + 1, ply, gives_check, true);
            if (score > alpha && reduction > 0)
                score = search_child(next, depth - 1, alpha, alpha + 1, ply, gives_check, !expect_cut);
            if (score > alpha && score < beta)
                score = search_child(next, depth - 1, alpha, beta, ply, gives_check, false);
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
                reward(move, tried, pos, depth, ply);
            }
            reward_captures(move, tried_captures, pos, depth);
            break;
        }
        if (quiet) tried.add(move);
        else if (move.is_capture()) tried_captures.add(move);
    }
    if (move_number == 0) {
        if (excluded != Move()) return alpha;  // it is the only move
        return in_check ? -(CHECKMATE - ply) : STALEMATE;
    }
    if (excluded != Move()) return best_score;  // says nothing about the whole position

    // Learn from the difference to the evaluation, but only where it was the position that was
    // misjudged and not a piece that hangs, and where a bound really contradicts it
    const bool tactical = best_move.is_capture() || best_move.is_promotion();
    const bool says_nothing = (best_score >= beta && best_score <= static_score) ||
                              (best_score <= original_alpha && best_score >= static_score);
    if (config.use_selective_search && !in_check && !tactical && !says_nothing && !is_mate(best_score))
        corrections.learn(pos, evaluation, best_score, depth, last_moves(ply));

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
    const Score original_alpha = alpha;
    size_t best = 0;
    bool found = false;

    root_depth = depth;
    pv.clear(0);
    for (size_t i = 0; i < scored.size() && best_score < beta; ++i) {
        Position next = root;
        internal::apply_move(next, scored[i].move);
        const Piece moved = internal::piece_at(root, scored[i].move.from());
        line[0].played = ContinuationHistory::index(moved, scored[i].move.to());
        const bool gives_check = internal::is_in_check(next, next.side_to_move);
        line[0].sound = gives_check && internal::exchange_score(root, scored[i].move) >= 0;
        const uint64_t nodes_before = nodes;
        Score score;
        if (i == 0 || score_all_moves) {
            score = search_child(next, depth - 1, alpha, beta, 0, gives_check, false);
        } else {
            score = search_child(next, depth - 1, alpha, alpha + 1, 0, gives_check, true);
            if (score > alpha && score < beta)
                score = search_child(next, depth - 1, alpha, beta, 0, gives_check, false);
        }
        scored[i].nodes += nodes - nodes_before;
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
    // scores are exact. If no move reached the window, none is known to be better than the
    // one that was best before.
    if (best_score <= original_alpha) scored[0].score = best_score;
    else std::rotate(scored.begin(), scored.begin() + best, scored.begin() + best + 1);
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
    if (limits.target && !limits.time) throw std::invalid_argument("A target time needs a time limit as well");

    const Clock::time_point start = Clock::now();
    std::optional<std::chrono::milliseconds> time = limits.time;
    if (!limits.depth && !time && !limits.nodes) time = DEFAULT_SEARCH_TIME;
    if (time) time = std::min<std::chrono::milliseconds>(*time, std::chrono::years(1));  // keep start + time in range

    const auto& game = internal::BoardAccess::impl(board);
    const Position& root = game.position;
    ttable.new_search();
    history.age();
    continuations.age();
    captures.age();
    killers = {};
    path.clear();
    for (const auto& entry : game.history) path.push_back(entry.before.zobrist_hash);
    root_index = path.size();
    path.push_back(root.zobrist_hash);
    line[0].static_score = internal::is_in_check(root, root.side_to_move)
                               ? -INFINITE_SCORE
                               : corrections.correct(root, static_evaluation(root));
    nodes = 0;
    aborted = false;
    deadline.reset();
    node_limit = UINT64_MAX;
    stop_requested = false;
    stop_token = limits.stop;

    SearchResult result;
    MoveList moves;
    internal::generate_legal_moves(root, moves);
    if (moves.empty()) {
        result.score = internal::is_in_check(root, root.side_to_move) ? -CHECKMATE : STALEMATE;
        return result;
    }
    order_moves(moves, root, Move(), 0);

    root_moves.clear();
    for (const Move move : moves) root_moves.push_back({move});

    // Something to return even if the search is stopped before finishing depth 1
    result.best_move = moves[0];
    result.score = static_evaluation(root);
    result.pv = {moves[0]};

    std::optional<TimeManager> manager;
    if (limits.target) manager.emplace(*limits.target, moves.size());

    const int max_depth = limits.depth.value_or(MAX_DEPTH);
    for (int depth = 1; depth <= max_depth; ++depth) {
        // Expect about the same score as before: a narrow window is faster to search,
        // but has to be widened whenever the score falls outside.
        Score window = INFINITE_SCORE;
        if (depth >= ASPIRATION_DEPTH && config.use_selective_search && !score_all_moves && !is_mate(result.score))
            window = ASPIRATION_WINDOW;
        Score alpha = std::max(result.score - window, -INFINITE_SCORE);
        Score beta = std::min(result.score + window, INFINITE_SCORE);

        for (RootMove& move : root_moves) move.nodes = 0;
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

        if (manager) {
            uint64_t total = 0;
            for (const RootMove& move : root_moves) total += move.nodes;
            if (manager->enough(result, total ? (double)root_moves[0].nodes / (double)total : 1)) break;
        }
        node_limit = limits.nodes.value_or(UINT64_MAX);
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
    impl->forget();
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
    for (const RootMove& root : root_moves) analysis.move_scores.emplace_back(root.move, root.score);
    return analysis;
}

void Engine::set_progress_callback(const std::function<void(int depth, uint64_t nodes)>& callback) {
    impl->progress_callback = callback;
}

void Engine::stop_search() {
    impl->stop_requested = true;
}

}  // namespace chess
