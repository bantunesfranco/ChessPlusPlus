#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "chess/Move.hpp"
#include "chess/types.hpp"
#include "internal/Bitboard.hpp"
#include "internal/EvalWeights.hpp"

namespace chess::internal {

    // Castling rights bitmask
    inline constexpr uint8_t WHITE_KINGSIDE = 1;
    inline constexpr uint8_t WHITE_QUEENSIDE = 2;
    inline constexpr uint8_t BLACK_KINGSIDE = 4;
    inline constexpr uint8_t BLACK_QUEENSIDE = 8;

    /// Everything about a position except how it was reached. Cheap to copy, so a
    /// move is undone by going back to a copy made before it.
    struct Position {
        static constexpr std::array<uint8_t, 64> empty_board() {
            std::array<uint8_t, 64> empty{};
            empty.fill((uint8_t)Piece::NONE);
            return empty;
        }

        // 12 bitboards: 6 piece types × 2 colors
        Bitboard pieces[2][6]{};    // [color][piece_type]

        // Convenience bitboards
        Bitboard occupancy[2]{};    // All pieces per color
        Bitboard occupancy_all = 0; // All pieces on board
        std::array<uint8_t, 64> board = empty_board();  // The Piece on every square
        Term piece_values;  // What the pieces are worth where they stand, White's minus Black's

        // Game state
        Color side_to_move = Color::WHITE;
        uint8_t castle_rights = 0;
        Square en_passant_square = Square::INVALID;  // Set after every double push
        uint16_t halfmove_clock = 0;    // For 50-move rule
        uint32_t fullmove_number = 1;   // Starting at 1, increments after black move

        // Equal for positions with the same pieces, side to move, castling rights and
        // en passant captures
        Hash zobrist_hash = 0;
    };

    [[nodiscard]] Position starting_position();

    [[nodiscard]] inline Piece piece_at(const Position& pos, const Square sq) { return (Piece)pos.board[(int)sq]; }

    /// Add a piece to an empty square, keeping occupancy and hash up to date
    void put_piece(Position& pos, Piece piece, Square sq);

    /// Hash of castling rights, en passant and side to move (everything but pieces)
    [[nodiscard]] Hash state_hash(const Position& pos);

    [[nodiscard]] Bitboard attackers(const Position& pos, Square sq, Color by);

    /// The same if these squares were occupied
    [[nodiscard]] Bitboard attackers(const Position& pos, Square sq, Color by, Bitboard occupancy);
    [[nodiscard]] bool is_in_check(const Position& pos, Color color);

    /// Pieces of a side that may leave their king in check by moving
    [[nodiscard]] Bitboard pinned_pieces(const Position& pos, Color color);

    /// Tells whether moves of the side to move give check, without playing them
    class CheckSquares {
    public:
        explicit CheckSquares(const Position& pos);

        /// Nothing if it takes a look at the position after the move to tell
        [[nodiscard]] std::optional<bool> gives_check(const Position& pos, const Move move) const {
            if (get_bit(uncovering, move.from()) || move.is_castling() || move.is_en_passant() || move.is_promotion())
                return std::nullopt;
            return get_bit(squares[(int)get_piece_type(piece_at(pos, move.from()))], move.to());
        }

    private:
        std::array<Bitboard, 6> squares;  // from where a piece of each type attacks the enemy king
        Bitboard uncovering;              // our pieces that uncover an attack on it by moving
    };

    /// Play a move from generate_pseudo_legal_moves
    void apply_move(Position& pos, Move move);

    /// Pass the turn, which is never legal but useful in search
    void apply_null_move(Position& pos);

    /// Moves that follow the rules for the piece but may leave the king in check
    void generate_pseudo_legal_moves(const Position& pos, MoveList& moves);
    void generate_legal_moves(const Position& pos, MoveList& moves);

    /// Only captures and promotions, pseudo-legal
    void generate_pseudo_legal_tactical_moves(const Position& pos, MoveList& moves);

    /// The legal moves of a side in check, in the order of generate_pseudo_legal_moves
    void generate_evasions(const Position& pos, MoveList& moves);
    [[nodiscard]] bool has_legal_move(const Position& pos);

    /// See Board::is_insufficient_material
    [[nodiscard]] bool is_insufficient_material(const Position& pos);

    /// Does this pseudo-legal move keep the king out of check?
    [[nodiscard]] bool keeps_king_safe(const Position& pos, Move move);

}  // namespace chess::internal
