# Chess Engine Library - Public API Design

## Overview

Design a clean, minimal public API that exposes core chess functionality while hiding implementation details. This allows users to:
- Create and manipulate board positions
- Generate legal moves
- Search for best moves
- Evaluate positions
- Play games programmatically

---

## API Organization

### Header Structure
```
include/
├── chess/
│   ├── types.hpp              # Squares, pieces, scores
│   ├── Move.hpp               # Move and MoveList
│   ├── Board.hpp              # Position, rules and history
│   ├── MoveGenerator.hpp      # Move filtering helpers
│   ├── PieceSquareTables.hpp  # Evaluation tables
│   ├── Eval.hpp               # Evaluation interface
│   ├── Search.hpp             # Engine
│   └── Uci.hpp                # Engine as a program for chess GUIs
└── chess.hpp                  # Single include (includes all above)

src/
├── Board.cpp, Move.cpp, Eval.cpp, Search.cpp, Uci.cpp, types.cpp
└── internal/                  # Not installed: bitboards, position and move
                               # generation, FEN, hashing, transposition table
```

### Public vs. Private Separation
```
Public API (in chess/ headers):
- Basic types: Square, Color, Piece, Move
- Board class: Position management
- Engine class: High-level interface
- Move generation: Legal move queries
- Search: Best move finding
- Evaluation: Position scoring

Internal (not exposed):
- Bitboard utilities
- Zobrist hashing internals
- Transposition table details
- Move ordering heuristics
- Search implementation details
```

---

## Core Type Definitions

### Header: `chess/types.hpp`
```cpp
#pragma once

#include <array>
#include <cstdint>
#include <cstdlib>
#include <string>

namespace chess {
    // Basic enumerations
    enum class Color : uint8_t { WHITE = 0, BLACK = 1 };

    enum class Square : uint8_t {
        A1, B1, C1, D1, E1, F1, G1, H1,
        A2, B2, C2, D2, E2, F2, G2, H2,
        A3, B3, C3, D3, E3, F3, G3, H3,
        A4, B4, C4, D4, E4, F4, G4, H4,
        A5, B5, C5, D5, E5, F5, G5, H5,
        A6, B6, C6, D6, E6, F6, G6, H6,
        A7, B7, C7, D7, E7, F7, G7, H7,
        A8, B8, C8, D8, E8, F8, G8, H8,
        INVALID = 64
    };

    enum class PieceType : uint8_t { PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING, NONE };

    enum class Piece : uint8_t {
        WHITE_PAWN, WHITE_KNIGHT, WHITE_BISHOP, WHITE_ROOK, WHITE_QUEEN, WHITE_KING,
        BLACK_PAWN, BLACK_KNIGHT, BLACK_BISHOP, BLACK_ROOK, BLACK_QUEEN, BLACK_KING,
        NONE = 12
    };

    using Hash  = uint64_t;  // Zobrist hash
    using Score = int32_t;   // Evaluation score in centipawns

    // Special score values. Being mated in n plies scores -(CHECKMATE - n).
    constexpr Score CHECKMATE = 32700;
    constexpr Score STALEMATE = 0;
    constexpr Score ILLEGAL_SCORE = -32768;

    inline constexpr std::array<Score, 6> PIECE_VALUES = { 100, 320, 330, 500, 900, 0 };

    // Move flags
    enum class MoveFlag : uint8_t {
        NORMAL = 0,
        CAPTURE = 1,
        PROMOTION = 2,
        CAPTURE_PROMOTION = 3,
        CASTLING = 4,
        EN_PASSANT = 5
    };

    // Utility functions for Square
    inline int square_file(Square sq) { return static_cast<int>(sq) % 8; }
    inline int square_rank(Square sq) { return static_cast<int>(sq) / 8; }
    inline Square make_square(const int file, const int rank) { return Square(file + rank * 8); }

    // Mate detection helpers
    inline bool is_mate(const Score s) { return std::abs(s) >= CHECKMATE - 100; }
    /// Moves (not plies) until mate, for a score where is_mate() is true
    inline int mate_distance(const Score s) { return (CHECKMATE - std::abs(s) + 1) / 2; }

    std::string square_to_string(Square sq);
    Square string_to_square(const std::string& s);
    char piece_to_char(Piece p);

    constexpr Color opposite(const Color c) { return c == Color::WHITE ? Color::BLACK : Color::WHITE; }

    constexpr Piece make_piece(const Color color, const PieceType type) {
        return type == PieceType::NONE ? Piece::NONE : Piece(static_cast<int>(color) * 6 + static_cast<int>(type));
    }

    constexpr PieceType get_piece_type(const Piece p) {
        return p == Piece::NONE ? PieceType::NONE : PieceType(static_cast<int>(p) % 6);
    }

    /// Color of a piece. Piece::NONE has no color, so check for it first.
    constexpr Color get_piece_color(const Piece p) {
        return static_cast<int>(p) < 6 ? Color::WHITE : Color::BLACK;
    }

}  // namespace chess
```

---

## Move Representation

### Header: `chess/Move.hpp`
```cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>

#include "types.hpp"

namespace chess {

    class Move {
    private:
        uint32_t data = 0;  // Packed move data

    public:
        Move() = default;

        /// Board works out the flag itself, so Move(from, to) is enough to play a
        /// move, including castling and en passant. A promotion needs its piece.
        /// @throws std::invalid_argument if a square is Square::INVALID
        Move(Square from, Square to, MoveFlag flag = MoveFlag::NORMAL,
             PieceType promotion = PieceType::NONE) {
            if (from >= Square::INVALID || to >= Square::INVALID)
                throw std::invalid_argument("Move needs two valid squares");
            data = (static_cast<int>(from)) |
                   (static_cast<int>(to) << 6) |
                   (static_cast<int>(flag) << 12) |
                   (static_cast<int>(promotion) << 15);
        }

        // Accessors
        [[nodiscard]] Square from() const { return Square(data & 0x3F); }
        [[nodiscard]] Square to() const { return Square((data >> 6) & 0x3F); }
        [[nodiscard]] MoveFlag flag() const { return MoveFlag((data >> 12) & 0x7); }
        [[nodiscard]] PieceType promotion() const { return PieceType((data >> 15) & 0x7); }

        // Query methods
        [[nodiscard]] bool is_capture() const {
            return flag() == MoveFlag::CAPTURE || flag() == MoveFlag::CAPTURE_PROMOTION || is_en_passant();
        }
        [[nodiscard]] bool is_promotion() const {
            return flag() == MoveFlag::PROMOTION || flag() == MoveFlag::CAPTURE_PROMOTION;
        }
        [[nodiscard]] bool is_castling() const { return flag() == MoveFlag::CASTLING; }
        [[nodiscard]] bool is_en_passant() const { return flag() == MoveFlag::EN_PASSANT; }

        // Comparison (includes the flag)
        bool operator==(const Move& other) const { return data == other.data; }
        bool operator!=(const Move& other) const { return data != other.data; }

        /// UCI notation, such as "e2e4" or "e7e8q"
        [[nodiscard]] std::string to_uci() const;

        /// Parse UCI notation. The text does not say whether a move is a capture,
        /// so the flag is only ever NORMAL or PROMOTION.
        /// @throws std::invalid_argument if the text is malformed
        [[nodiscard]] static Move from_uci(const std::string& uci_str);

        [[nodiscard]] uint32_t raw() const { return data; }
    };

    // Move list for generator
    class MoveList {
    private:
        std::array<Move, 256> moves;
        size_t count = 0;

    public:
        void add(const Move m) { moves[count++] = m; }
        void clear() { count = 0; }

        [[nodiscard]] size_t size() const { return count; }
        [[nodiscard]] bool empty() const { return count == 0; }

        Move operator[](const size_t idx) const { return moves[idx]; }
        [[nodiscard]] Move at(const size_t idx) const {
            if (idx >= count) throw std::out_of_range("MoveList index out of range");
            return moves[idx];
        }

        // Iterator support
        auto begin() { return moves.begin(); }
        auto end() { return moves.begin() + count; }
        [[nodiscard]] auto begin() const { return moves.begin(); }
        [[nodiscard]] auto end() const { return moves.begin() + count; }
    };
}  // namespace chess
```

---

## Board State Management

### Header: `chess/Board.hpp`
```cpp
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "types.hpp"
#include "Move.hpp"

namespace chess {

    namespace internal { struct BoardAccess; }

    class Board {
public:
    /// Starts at the standard starting position
    Board();
    ~Board();
    Board(const Board& board);
    Board& operator=(const Board& other);

    /// A moved-from board may only be assigned to or destroyed
    Board(Board&& other) noexcept;
    Board& operator=(Board&& other) noexcept;

    // === Initialization ===

    /// Load position from FEN string and clear the move history
    /// @param fen Forsyth-Edwards Notation string, with all six fields
    /// @throws std::invalid_argument if the FEN is malformed or the position cannot
    ///         be played: each side needs one king, pawns cannot stand on the first
    ///         or last rank, castling rights and the en passant square must match the
    ///         pieces, and the side that just moved cannot be in check.
    ///         The board is unchanged if this throws.
    void load_fen(const std::string& fen);

    /// Get current position as FEN
    /// @return FEN string representation
    [[nodiscard]] std::string to_fen() const;

    /// Reset to standard starting position
    void reset();

    // === Board Queries ===

    /// Get piece at square (Piece::NONE if empty)
    [[nodiscard]] Piece piece_at(Square sq) const;

    /// Get all pieces of type for color
    [[nodiscard]] std::vector<Square> pieces_of_type(Color color, PieceType type) const;

    /// Get all pieces for a color
    [[nodiscard]] std::vector<Square> pieces_of_color(Color color) const;

    /// Whose turn is it?
    [[nodiscard]] Color side_to_move() const;

    /// Can this color castle kingside?
    [[nodiscard]] bool can_castle_kingside(Color color) const;

    /// Can this color castle queenside?
    [[nodiscard]] bool can_castle_queenside(Color color) const;

    /// Get en passant target square (or INVALID if none)
    [[nodiscard]] Square en_passant_square() const;

    /// Get halfmove clock (for 50-move rule)
    [[nodiscard]] int halfmove_clock() const;

    /// Get fullmove number
    [[nodiscard]] int fullmove_number() const;

    // === Move Handling ===

    /// Generate all legal moves
    /// @param moves MoveList to fill with legal moves
    void generate_moves(MoveList& moves) const;

    /// Generate only legal captures, including en passant and capturing promotions
    void generate_captures(MoveList& moves) const;

    /// Check if a move is legal. Compares squares and promotion piece; the flag is ignored.
    [[nodiscard]] bool is_legal_move(Move move) const;

    /// Make a move (modifies board state). As in is_legal_move, the flag is ignored.
    /// @throws std::invalid_argument if move is illegal
    void make_move(Move move);

    /// Undo the last move
    /// @throws std::runtime_error if no moves to undo
    void undo_move();

    /// Get move history
    [[nodiscard]] std::vector<Move> move_history() const;

    /// Clear move history. Earlier positions no longer count as repetitions.
    void clear_history();

    // === Game State Queries ===

    /// Is the current side in check?
    [[nodiscard]] bool is_in_check() const;

    /// Is current position checkmate?
    [[nodiscard]] bool is_checkmate() const;

    /// Is current position stalemate?
    [[nodiscard]] bool is_stalemate() const;

    /// Has game reached 50-move rule draw?
    [[nodiscard]] bool is_50_move_draw() const;

    /// How many times the current position occurred before now
    [[nodiscard]] int position_repetitions() const;

    /// Is this at least the third occurrence of the current position?
    [[nodiscard]] bool is_threefold_repetition() const;

    /// Is checkmate impossible for both sides, whatever they play? True for bare kings,
    /// a single bishop or knight, and bishops that all stand on the same colour.
    [[nodiscard]] bool is_insufficient_material() const;

    /// Is game over? (checkmate, stalemate, draws)
    [[nodiscard]] bool is_game_over() const;

    /// Get game result: 1.0 (white win), 0.5 (draw), 0.0 (black win), none if ongoing
    [[nodiscard]] std::optional<double> game_result() const;

    // === Display ===

    /// ASCII representation of board
    [[nodiscard]] std::string to_string() const;

    // === Advanced Queries ===

    /// Get piece square hash (for transposition table, if needed)
    [[nodiscard]] Hash zobrist_hash() const;

    /// Check if the position could occur in a game, going by piece counts (including
    /// promoted pieces) and the number of checkers. load_fen has already rejected
    /// positions that cannot be played at all.
    [[nodiscard]] bool is_valid_position() const;

private:
    friend struct internal::BoardAccess;

    // Internal state (opaque to user)
    class Impl;
    std::unique_ptr<Impl> impl;
};

}  // namespace chess
```

---

## Move Generation Interface

### Header: `chess/MoveGenerator.hpp`
```cpp
#pragma once

#include <functional>

#include "Move.hpp"
#include "Board.hpp"

namespace chess {

    class MoveGenerator {
    public:
        MoveGenerator() = default;

        /// Generate all legal moves for board position
        static void generate_all_moves(const Board& board, MoveList& moves) {
            board.generate_moves(moves);
        }

        /// Generate only captures and promotions
        static void generate_tactical_moves(const Board& board, MoveList& moves) {
            board.generate_moves(moves);
            filter_moves(moves, [](const Move move) { return move.is_capture() || move.is_promotion(); });
        }

        /// Check if a specific move is legal
        static bool is_legal(const Board& board, const Move& move) {
            return board.is_legal_move(move);
        }

        /// Filter moves: keep only those matching predicate
        static void filter_moves(MoveList& moves, const std::function<bool(Move)>& predicate) {
            MoveList filtered;
            for (const auto move : moves) {
                if (predicate(move)) {
                    filtered.add(move);
                }
            }
            moves = filtered;
        }
    };

} // namespace chess
```

---

## Position Evaluation

### Header: `chess/Eval.hpp`
```cpp
#pragma once

#include <memory>

#include "types.hpp"
#include "Board.hpp"
#include "PieceSquareTables.hpp"

namespace chess {

    class Evaluator {
    public:
        Evaluator();
        explicit Evaluator(const PieceSquareTables& pst);  // copies the tables
        ~Evaluator();
        Evaluator(Evaluator&& other) noexcept;
        Evaluator& operator=(Evaluator&& other) noexcept;

        /// Evaluate position from perspective of side to move
        /// Positive = side to move winning, Negative = side to move losing
        /// Static: does not look for checkmate or stalemate
        /// @param board Position to evaluate
        /// @return Score in centipawns
        [[nodiscard]] Score evaluate(const Board& board) const;

        /// Evaluate from white's perspective (always)
        /// @return Score in centipawns (positive = white winning)
        [[nodiscard]] Score evaluate_white(const Board& board) const;

        /// Get material balance (in centipawns) from perspective of side to move
        /// Simple piece count without positional factors
        [[nodiscard]] Score material_count(const Board& board) const;

        /// Estimate phase: 0.0 (endgame) to 1.0 (midgame opening)
        [[nodiscard]] double get_phase(const Board& board) const;

    private:
        class Impl;
        std::unique_ptr<Impl> impl;
    };

}  // namespace chess
```

---

## Search & Engine

### Header: `chess/Search.hpp`
```cpp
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
```

---

## UCI Interface

### Header: `chess/Uci.hpp`
```cpp
#pragma once

#include <iosfwd>

namespace chess {

/// Speak the Universal Chess Interface, the protocol that chess GUIs use to run
/// engines, until "quit" or the end of the input. If the input ends during a search
/// that has a limit, the search is finished first, so commands can also be piped in:
///
///     printf 'position startpos\ngo depth 6\n' | chess-uci
void run_uci(std::istream& in, std::ostream& out);

}  // namespace chess
```

---

## Main Include File

### Header: `chess.hpp`
```cpp
#pragma once

// Single header to include entire chess library
#include "chess/types.hpp"
#include "chess/Move.hpp"
#include "chess/MoveGenerator.hpp"
#include "chess/Board.hpp"
#include "chess/Eval.hpp"
#include "chess/Search.hpp"
#include "chess/Uci.hpp"

// Convenience namespace alias
namespace ch = chess;
```

---

## Usage Examples

### Basic Usage
```cpp
#include <chess.hpp>

int main() {
    using namespace chess;
    
    // Create board
    Board board;
    board.reset();  // Starting position
    
    // Make a move
    board.make_move(Move(Square::E2, Square::E4));
    
    // Print board
    std::cout << board.to_string() << std::endl;
    
    // Get legal moves
    MoveList moves;
    board.generate_moves(moves);
    std::cout << "Legal moves: " << moves.size() << std::endl;
    
    return 0;
}
```

### Engine Search
```cpp
#include <chess.hpp>

int main() {
    using namespace chess;
    
    Board board;
    board.load_fen("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1");
    
    Engine engine;
    auto result = engine.find_best_move(board, {.depth = 20, .time = std::chrono::milliseconds(5000)});
    
    std::cout << "Best move: " << result.best_move->to_uci() << std::endl;
    std::cout << "Score: " << result.score << " cp" << std::endl;
    std::cout << "Depth: " << result.depth << std::endl;
    std::cout << "Nodes: " << result.nodes_searched << std::endl;
    std::cout << "Time: " << result.search_time << " s" << std::endl;
    
    return 0;
}
```

### Position Analysis
```cpp
#include <chess.hpp>

int main() {
    using namespace chess;
    
    Board board;
    board.load_fen("r1bqkb1r/pppppppp/2n2n2/8/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 4 4");
    
    Engine engine;
    auto analysis = engine.analyze(board, 6);
    
    std::cout << "Best: " << analysis.best_move->to_uci() << std::endl;
    std::cout << "Score: " << analysis.score << " cp" << std::endl;
    std::cout << "PV: ";
    for (const auto& move : analysis.pv) {
        std::cout << move.to_uci() << " ";
    }
    std::cout << std::endl;
    
    return 0;
}
```

---

## Design Principles

### 1. **Simplicity First**
- Public API minimal and intuitive
- Complex details hidden in `Impl` pointers
- No template hell or header bloat

### 2. **Clear Intent**
- Method names explicit (`is_legal_move` not `valid()`)
- Return types obvious (`std::optional` for optional values)
- Strong types (`Square`, `Color` enums not ints)

### 3. **Error Handling**
```cpp
// Prefer exceptions for error conditions
try {
    board.make_move(illegal_move);  // Throws std::invalid_argument
} catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << std::endl;
}

// Or check first
if (board.is_legal_move(move)) {
    board.make_move(move);
}
```

### 4. **Performance Options**
```cpp
// Users can configure engine behavior
SearchConfig config;
config.use_transposition_table = false;    // Lighter weight
config.tt_size_mb = 256;                   // More memory = stronger
engine.set_config(config);
engine.find_best_move(board, {.depth = 10}); // Shallow search = faster
```

### 5. **Iterator/Range Support**
```cpp
MoveList moves;
board.generate_moves(moves);

// C++11 range-based for loop
for (Move move : moves) {
    std::cout << move.to_uci() << std::endl;
}

// STL algorithms
std::vector<Move> captures;
std::copy_if(moves.begin(), moves.end(),
             std::back_inserter(captures),
             [](Move m) { return m.is_capture(); });
```

---

## Compilation

The project needs C++23 and builds with Forge; see the README and `project.toml`.
`forge install --prefix DIR` installs the library, public headers and a pkg-config file.

---

## Future Extensions (Keep API Stable!)

When adding features, maintain backward compatibility:

```cpp
// Good: Adds new functionality without breaking existing code
namespace chess {
    class Board {
        // ... existing methods ...
        
        // New in v1.1.0
        bool is_seventyfive_move_draw() const;
    };
}

// Bad: Would break existing code
class Board {
    // Removing or changing existing methods!
};
```

---

## Summary: Public API Checklist

✅ Board representation and FEN I/O
✅ Legal move generation
✅ Move validation and execution (with undo)
✅ Game state queries (check, mate, draws)
✅ Position evaluation
✅ Search and best move finding
✅ Configurable search parameters
✅ Time/depth control
✅ Principal variation extraction
✅ Analysis interface
✅ Clear error handling
✅ Iterator support for results
✅ No leaky abstractions (bitboards hidden)
✅ Forge build and pkg-config integration

