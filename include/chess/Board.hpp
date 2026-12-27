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
