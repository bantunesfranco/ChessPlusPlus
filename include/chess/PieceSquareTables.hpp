#pragma once

#include "types.hpp"

#include <algorithm>
#include <array>

namespace chess {

    // Bonuses for pawn placement (midgame)
    // White's perspective, for this and all tables below: the first row is rank 1
    constexpr int PAWN_MG[64] = {
           0,    0,    0,    0,    0,    0,    0,    0,
           6,    5,    5,    6,   10,   18,   15,    2,
          17,    5,   10,    9,   16,   17,   18,    6,
           6,    0,   18,   27,   28,   24,    8,   -6,
          16,    7,   22,   26,   32,   44,    5,   -4,
          26,   19,   17,   45,   35,   33,   10,    8,
         125,   52,   41,   26,   40,   39,   37,   50,
           0,    0,    0,    0,    0,    0,    0,    0,
    };

    // Bonuses for pawn placement (endgame)
    constexpr int PAWN_EG[64] = {
           0,    0,    0,    0,    0,    0,    0,    0,
          27,   30,   32,   16,   16,   32,   30,   27,
          22,   24,   23,   27,   27,   23,   24,   22,
          31,   35,   20,   15,   15,   20,   35,   31,
          34,   38,   26,   23,   23,   26,   38,   34,
          66,   65,   56,   40,   40,   56,   65,   66,
          75,  112,  102,   94,   94,  102,  112,   75,
           0,    0,    0,    0,    0,    0,    0,    0,
    };

    // Knights love the center during middlegame
    constexpr int KNIGHT_MG[64] = {
         -45,  -21,  -12,   -6,  -22,  -23,  -13,  -61,
         -35,   -8,   -8,    2,    4,   -1,    6,  -22,
         -27,  -12,   -7,   -2,    8,    5,    2,   -8,
         -15,  -13,    4,   17,   14,   17,   -6,   13,
          27,    0,   -3,   26,   17,    7,    9,   25,
           6,   25,   31,   45,   36,   50,   40,    5,
          -9,  -18,   24,   31,    9,   40,    8,   -1,
         -38,  -15,  -17,  -17,   -9,  -15,   -7,  -13,
    };

    // Endgame: knights still like center, but less critical
    constexpr int KNIGHT_EG[64] = {
         -18,  -26,   -9,  -23,  -23,   -9,  -26,  -18,
          -9,   -6,   -6,    2,    2,   -6,   -6,   -9,
         -13,    6,    4,    9,    9,    4,    6,  -13,
          11,   13,   23,   15,   15,   23,   13,   11,
          -5,   12,   21,   22,   22,   21,   12,   -5,
           1,    2,    7,   19,   19,    7,    2,    1,
          -6,   -2,   -3,   10,   10,   -3,   -2,   -6,
         -19,   -5,   -7,   -7,   -7,   -7,   -5,  -19,
    };

    // Bishops control long diagonals; prefer open positions
    constexpr int BISHOP_MG[64] = {
          -7,  -20,   -2,  -13,   -8,  -20,    0,  -25,
          17,    6,   11,    4,   -2,   14,    2,    7,
          -8,   18,    2,    0,    8,   -1,    6,  -13,
          -1,    4,    8,   23,   18,   14,    0,   -1,
           0,   -3,    0,   29,   34,    2,   17,   -8,
         -34,   -6,   -2,    4,   21,    9,   23,    6,
         -34,   -1,  -12,   -6,    0,   22,   -4,    5,
           2,   11,  -27,   10,  -16,   -5,    8,  -12,
    };

    constexpr int BISHOP_EG[64] = {
         -17,  -13,   -4,   -1,   -1,   -4,  -13,  -17,
         -18,   -8,   -3,    3,    3,   -3,   -8,  -18,
          17,   -2,    4,    8,    8,    4,   -2,   17,
           1,   13,   10,    1,    1,   10,   13,    1,
           1,    2,    6,    3,    3,    6,    2,    1,
           1,   11,    9,    0,    0,    9,   11,    1,
          -4,   -7,   -7,    2,    2,   -7,   -7,   -4,
          11,   -4,   -7,  -21,  -21,   -7,   -4,   11,
    };

    // Rooks want open files and 7th rank (behind enemy pawns)
    constexpr int ROOK_MG[64] = {
         -14,   -6,   -2,    0,   12,    8,   -7,   -6,
         -22,   -7,    5,  -13,  -11,    3,    3,  -27,
         -33,   -6,  -31,  -24,  -19,  -18,   -1,  -29,
         -17,   -1,   -9,  -16,  -19,  -22,   -7,  -22,
           6,   -3,    1,   -5,   19,    4,   -4,    7,
          16,   20,   24,   21,    6,   37,   16,   23,
         -12,    5,   43,   37,   23,   26,   16,   32,
           7,   25,    4,   -6,   17,   -5,   11,   26,
    };

    // Endgame: rooks more flexible, centralization matters
    constexpr int ROOK_EG[64] = {
         -19,  -15,  -16,  -29,  -29,  -16,  -15,  -19,
         -15,   -9,  -21,    2,    2,  -21,   -9,  -15,
           1,   -7,    5,    1,    1,    5,   -7,    1,
           9,    8,    6,   10,   10,    6,    8,    9,
          -1,    5,    4,   -3,   -3,    4,    5,   -1,
           6,    8,   -5,   10,   10,   -5,    8,    6,
          16,   15,    1,   14,   14,    1,   15,   16,
          14,    4,   13,   16,   16,   13,    4,   14,
    };

    // Queens are flexible; generally centralize but not as aggressive
    constexpr int QUEEN_MG[64] = {
         -19,   -8,    0,   11,   -9,  -19,  -19,    8,
           0,    1,   13,   13,    8,   -4,   -2,   18,
          -7,    7,   -3,   -4,   -5,   -2,    3,   14,
           7,   -6,    1,   -7,    3,    4,    5,   -1,
         -28,   -9,  -22,   14,   27,   12,   22,    7,
         -27,    2,   20,   23,   30,   52,   19,   19,
         -12,  -29,    5,   12,   15,   41,   15,    4,
          -1,    1,   18,   15,   19,   -9,    1,   15,
    };

    constexpr int QUEEN_EG[64] = {
         -13,  -17,  -18,  -42,  -42,  -18,  -17,  -13,
         -17,  -22,  -36,  -29,  -29,  -36,  -22,  -17,
         -15,  -16,    8,    3,    3,    8,  -16,  -15,
           7,   15,   15,   13,   13,   15,   15,    7,
          20,   23,   28,  -21,  -21,   28,   23,   20,
           6,   17,   11,   -3,   -3,   11,   17,    6,
           5,   12,   13,    6,    6,   13,   12,    5,
         -19,  -10,   -1,   21,   21,   -1,  -10,  -19,
    };

    // During middlegame, king safety is CRITICAL
    // Incentivize staying in corner (castled position)
    constexpr int KING_MG[64] = {
          18,   42,   21,   -8,    3,   -7,   40,   29,
           9,   31,   -2,  -20,  -26,   -3,   22,    8,
           6,  -11,  -32,  -63,  -46,   -2,    8,   11,
         -21,  -21,  -20,  -65,  -45,  -17,  -34,  -10,
         -27,  -36,  -50,  -53,  -75,  -32,  -29,  -35,
         -30,  -30,  -39,  -47,  -53,  -32,  -30,  -30,
         -27,  -42,  -40,  -48,  -49,  -34,  -42,  -32,
         -34,  -40,  -42,  -49,  -48,  -40,  -36,  -28,
    };

    // In endgame with few pieces, king becomes powerful
    // Incentivize king moving toward center
    constexpr int KING_EG[64] = {
         -13,  -25,  -18,  -20,  -20,  -18,  -25,  -13,
          -9,  -12,   -9,    4,    4,   -9,  -12,   -9,
          -5,    0,    2,    5,    5,    2,    0,   -5,
         -12,    9,    3,   12,   12,    3,    9,  -12,
          -1,   16,   15,   10,   10,   15,   16,   -1,
           1,   30,   16,    5,    5,   16,   30,    1,
          -7,   35,   19,   12,   12,   19,   35,   -7,
         -17,    5,  -14,    2,    2,  -14,    5,  -17,
    };

    class PieceSquareTables {
    private:
        // Tables for each piece type (endgame and midgame)
        std::array<std::array<int, 64>, 6> midgame_tables;
        std::array<std::array<int, 64>, 6> endgame_tables;

    public:
        PieceSquareTables() {
            // Initialize with evaluation bonuses
            std::copy(PAWN_MG, PAWN_MG + 64, midgame_tables[(int)PieceType::PAWN].begin());
            std::copy(PAWN_EG, PAWN_EG + 64, endgame_tables[(int)PieceType::PAWN].begin());

            std::copy(KNIGHT_MG, KNIGHT_MG + 64, midgame_tables[(int)PieceType::KNIGHT].begin());
            std::copy(KNIGHT_EG, KNIGHT_EG + 64, endgame_tables[(int)PieceType::KNIGHT].begin());

            std::copy(BISHOP_MG, BISHOP_MG + 64, midgame_tables[(int)PieceType::BISHOP].begin());
            std::copy(BISHOP_EG, BISHOP_EG + 64, endgame_tables[(int)PieceType::BISHOP].begin());

            std::copy(ROOK_MG, ROOK_MG + 64, midgame_tables[(int)PieceType::ROOK].begin());
            std::copy(ROOK_EG, ROOK_EG + 64, endgame_tables[(int)PieceType::ROOK].begin());

            std::copy(QUEEN_MG, QUEEN_MG + 64, midgame_tables[(int)PieceType::QUEEN].begin());
            std::copy(QUEEN_EG, QUEEN_EG + 64, endgame_tables[(int)PieceType::QUEEN].begin());

            std::copy(KING_MG, KING_MG + 64, midgame_tables[(int)PieceType::KING].begin());
            std::copy(KING_EG, KING_EG + 64, endgame_tables[(int)PieceType::KING].begin());
        }


        [[nodiscard]] int get_midgame_value(const PieceType pt, const Square sq, const Color c) const {
            if (c == Color::WHITE)
                return midgame_tables[(int)pt][(int)sq];

            // Flip rank only (not entire square)
            const int file = (int)sq % 8;
            const int rank = 7 - ((int)sq / 8);
            const int flipped = rank * 8 + file;
            return midgame_tables[(int)pt][flipped];
        }

        [[nodiscard]] int get_endgame_value(const PieceType pt, const Square sq, const Color c) const {
            if (c == Color::WHITE)
                return endgame_tables[(int)pt][(int)sq];

            // Flip rank only
            const int file = (int)sq % 8;
            const int rank = 7 - ((int)sq / 8);
            const int flipped = rank * 8 + file;
            return endgame_tables[(int)pt][flipped];
        }

        [[nodiscard]] int get_value(const PieceType pt, const Square sq, const Color c, const int phase) const {
            // Interpolate between midgame and endgame, phase ranges from 0 (endgame) to 256 (midgame)
            const int mg_score = get_midgame_value(pt, sq, c);
            const int eg_score = get_endgame_value(pt, sq, c);
            return (mg_score * phase + eg_score * (256 - phase)) / 256;
        }
    };
}
