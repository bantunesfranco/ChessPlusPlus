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
        return PieceType(static_cast<int>(p) - (p >= Piece::BLACK_PAWN ? 6 : 0));  // NONE follows the black pieces
    }

    /// Color of a piece. Piece::NONE has no color, so check for it first.
    constexpr Color get_piece_color(const Piece p) {
        return static_cast<int>(p) < 6 ? Color::WHITE : Color::BLACK;
    }

}  // namespace chess
