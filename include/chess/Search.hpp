#pragma once

#include "types.hpp"
#include "Board.hpp"
#include "Move.hpp"

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <stop_token>
#include <utility>
#include <vector>

namespace chess {

/// Deepest search that can be asked for
inline constexpr int MAX_DEPTH = 64;

// ============================================================================
// Search Configuration & Results
// ============================================================================

/// When to stop searching: at whichever limit is reached first.
/// With no limit set, the search uses DEFAULT_SEARCH_TIME.
///
///     engine.find_best_move(board, {.depth = 6});
///     engine.find_best_move(board, {.time = 500ms});
struct SearchLimits {
    std::optional<int> depth = std::nullopt;                       // 1 to MAX_DEPTH
    std::optional<std::chrono::milliseconds> time = std::nullopt;  // depth 1 always completes

    std::optional<uint64_t> nodes = std::nullopt;  // positions to search, likewise

    /// For games with a clock, needs `time` as well: aim for about this long. The search
    /// takes less when the move is clear and more, up to `time`, when it is not.
    std::optional<std::chrono::milliseconds> target = std::nullopt;

    std::stop_token stop = {};  // for std::jthread; works even before the search begins
};

inline constexpr std::chrono::milliseconds DEFAULT_SEARCH_TIME{5000};

struct SearchResult {
    std::optional<Move> best_move;  // empty if the game is over (no legal moves)
    Score score = 0;                // from the perspective of the side to move
    int depth = 0;                  // last depth searched completely
    uint64_t nodes_searched = 0;
    double search_time = 0.0;       // seconds
    std::vector<Move> pv;           // expected line of play, starting with best_move
};

struct SearchConfig {
    int tt_size_mb = 64;
    bool use_transposition_table = true;
    bool use_quiescence_search = true;
    bool use_move_ordering = true;
    bool use_selective_search = true;  // look less deeply at moves that are unlikely to matter
    std::function<void(const SearchResult&)> on_iteration_complete = nullptr;
};

// ============================================================================
// Engine Interface
// ============================================================================

/// Use one Engine per thread. Only stop_search() may be called while another
/// thread is searching.
class Engine {
public:
    Engine();
    explicit Engine(const SearchConfig& config);
    ~Engine();

    /// A moved-from engine may only be assigned to or destroyed
    Engine(Engine&& other) noexcept;
    Engine& operator=(Engine&& other) noexcept;

    /// @throws std::invalid_argument if tt_size_mb is not positive
    void set_config(const SearchConfig& config);
    [[nodiscard]] SearchConfig get_config() const;

    /// Resize the transposition table, which also clears it
    /// @throws std::invalid_argument if mb is not positive
    void set_tt_size(int mb);

    /// Forget what earlier searches found and learned, as for a new game
    void clear_cache();

    /// Search with iterative deepening
    /// @throws std::invalid_argument if a limit is out of range
    [[nodiscard]] SearchResult find_best_move(const Board& board, const SearchLimits& limits = {});

    /// Static evaluation from the perspective of the side to move
    [[nodiscard]] Score evaluate(const Board& board) const;

    /// Search to this depth and return the expected line of play
    [[nodiscard]] std::vector<Move> get_principal_variation(const Board& board, int depth);

    /// Legal moves in the order the search would try them
    [[nodiscard]] MoveList get_ranked_moves(const Board& board) const;

    struct Analysis {
        std::optional<Move> best_move;
        std::vector<Move> pv;
        Score score = 0;
        int depth = 0;
        std::vector<std::pair<Move, Score>> move_scores;  // every legal move, best first
    };

    /// Score every legal move. Slower than find_best_move, which can skip bad moves.
    [[nodiscard]] Analysis analyze(const Board& board, int depth);

    /// Called after each completed depth, in addition to on_iteration_complete
    void set_progress_callback(const std::function<void(int depth, uint64_t nodes)>& callback);

    /// Stop the search in progress, from a callback or another thread. The search
    /// returns its last completed depth. Has no effect on searches started later.
    void stop_search();

private:
    class Impl;
    std::unique_ptr<Impl> impl;
};

}  // namespace chess
