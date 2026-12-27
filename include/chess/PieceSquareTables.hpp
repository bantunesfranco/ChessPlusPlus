#pragma once

#include "types.hpp"

#include <algorithm>
#include <array>

namespace chess {

    // Bonuses for pawn placement (midgame)
    // White's perspective, for this and all tables below: the first row is rank 1
    constexpr int PAWN_MG[64] = {
           0,    0,    0,    0,    0,    0,    0,    0,
           6,   26,    7,   13,   13,   42,   45,    8,
           5,    6,   12,    8,   18,   16,   31,   10,
          -5,    2,   10,   31,   30,   32,   14,  -12,
          13,   12,   16,   27,   29,   28,   14,  -15,
          -7,    3,   12,   38,   38,   35,   13,   12,
         102,   39,    8,   94,   63,   19,   20,   56,
           0,    0,    0,    0,    0,    0,    0,    0,
    };

    // Bonuses for pawn placement (endgame)
    constexpr int PAWN_EG[64] = {
           0,    0,    0,    0,    0,    0,    0,    0,
          28,   30,   37,   29,   29,   37,   30,   28,
          16,   22,   18,   23,   23,   18,   22,   16,
          26,   32,   19,    1,    1,   19,   32,   26,
          40,   38,   24,   12,   12,   24,   38,   40,
          65,   73,   48,   31,   31,   48,   73,   65,
          90,  124,  121,   93,   93,  121,  124,   90,
           0,    0,    0,    0,    0,    0,    0,    0,
    };

    // Knights love the center during middlegame
    constexpr int KNIGHT_MG[64] = {
         -80,  -19,  -24,    6,  -17,  -13,   -4,  -64,
         -21,  -26,  -30,    6,   11,    4,  -13,  -13,
         -22,    1,   -3,   18,   21,   17,   24,   -2,
           5,   -3,   18,   24,   23,   29,   23,   22,
          26,    7,   15,   30,   25,   29,   27,   44,
         -13,   -2,   50,   42,   34,   63,   23,   -9,
         -25,   -2,  -10,   17,    3,   43,   -5,  -42,
         -86,  -14,  -34,  -17,   14,  -45,  -17,  -11,
    };

    // Endgame: knights still like center, but less critical
    constexpr int KNIGHT_EG[64] = {
         -31,  -18,  -15,  -12,  -12,  -15,  -18,  -31,
         -19,  -29,  -14,   -2,   -2,  -14,  -29,  -19,
         -14,    2,    5,   12,   12,    5,    2,  -14,
           1,   17,   25,   31,   31,   25,   17,    1,
           9,   13,   23,   36,   36,   23,   13,    9,
           2,   -6,   11,   27,   27,   11,   -6,    2,
          20,   21,   -8,   17,   17,   -8,   21,   20,
         -36,  -16,  -10,    4,    4,  -10,  -16,  -36,
    };

    // Bishops control long diagonals; prefer open positions
    constexpr int BISHOP_MG[64] = {
          -1,  -11,  -11,   -7,   -8,  -13,   30,  -24,
          38,    8,   13,   -1,   13,    5,   27,   18,
          -6,   10,   14,    6,    6,   20,   21,  -10,
          27,    7,   14,   17,   14,    8,    1,    6,
           3,    0,   -3,   40,   25,   23,    9,   -5,
          -3,   14,   -5,   40,   61,    8,   25,    0,
         -18,  -33,  -32,   -1,   23,  -15,  -32,  -11,
         -51,    6,  -47,   -2,   -8,  -39,  -33,  -28,
    };

    constexpr int BISHOP_EG[64] = {
         -22,  -10,  -13,  -15,  -15,  -13,  -10,  -22,
          -4,   -7,  -12,  -12,  -12,  -12,   -7,   -4,
           0,    2,    0,   11,   11,    0,    2,    0,
         -14,    5,    8,   15,   15,    8,    5,  -14,
          -9,    7,   11,   19,   19,   11,    7,   -9,
          -6,    4,    7,    1,    1,    7,    4,   -6,
          -5,   18,   13,   20,   20,   13,   18,   -5,
          10,    0,    7,    3,    3,    7,    0,   10,
    };

    // Rooks want open files and 7th rank (behind enemy pawns)
    constexpr int ROOK_MG[64] = {
          -6,   -5,    7,    9,   15,    8,  -18,  -11,
         -18,   -8,   -3,   -3,  -22,    7,   -5,  -60,
         -30,  -42,  -41,  -36,  -19,  -37,   -2,  -25,
         -27,  -45,  -28,  -31,  -19,  -19,  -39,  -16,
          -8,   14,    6,    4,   23,   40,   16,  -11,
          16,   22,   36,   33,   63,   36,   19,   15,
          32,    2,   49,   75,   60,   53,   -3,   12,
          25,   -5,   23,    8,   10,   22,   19,   40,
    };

    // Endgame: rooks more flexible, centralization matters
    constexpr int ROOK_EG[64] = {
         -15,  -12,  -11,  -14,  -14,  -11,  -12,  -15,
         -24,  -15,  -22,  -17,  -17,  -22,  -15,  -24,
           1,    3,    9,    1,    1,    9,    3,    1,
          -5,   13,   18,   11,   11,   18,   13,   -5,
          19,   16,   13,    3,    3,   13,   16,   19,
          12,    6,   13,    6,    6,   13,    6,   12,
          21,   24,    9,    8,    8,    9,   24,   21,
          13,   10,   14,   27,   27,   14,   10,   13,
    };

    // Queens are flexible; generally centralize but not as aggressive
    constexpr int QUEEN_MG[64] = {
          -5,  -20,   10,   16,    8,  -51,  -40,  -13,
          -4,   13,   20,   26,   27,    8,    8,    0,
         -17,    8,    8,    5,   16,   17,   24,   11,
          -6,  -12,  -12,   -2,    0,    5,    0,   11,
         -12,  -22,  -19,   -3,   15,   19,   22,   18,
         -29,    0,  -29,   22,   44,   60,   35,   34,
         -26,  -37,    0,   14,   49,   39,   28,   43,
          36,   28,   47,   31,   28,   18,   26,   23,
    };

    constexpr int QUEEN_EG[64] = {
         -38,  -26,  -49,  -56,  -56,  -49,  -26,  -38,
          -6,  -59,  -71,  -66,  -66,  -71,  -59,   -6,
         -31,  -37,   -4,   -2,   -2,   -4,  -37,  -31,
          -4,   30,   31,   50,   50,   31,   30,   -4,
          39,   37,   50,   51,   51,   50,   37,   39,
          24,   19,   47,   44,   44,   47,   19,   24,
           7,   33,   30,   48,   48,   30,   33,    7,
          -9,   10,   16,   30,   30,   16,   10,   -9,
    };

    // During middlegame, king safety is CRITICAL
    // Incentivize staying in corner (castled position)
    constexpr int KING_MG[64] = {
         -36,   23,   20,  -39,   -7,  -35,   33,   24,
          29,    5,  -14,  -40,  -37,    0,   18,   26,
          25,    9,  -17,  -30,  -50,  -17,   21,   -7,
           8,   -7,  -40,  -67,  -47,  -62,  -19,  -55,
           4,   -2,  -27,  -73,  -74,  -39,  -21,  -33,
         -10,  -35,  -34,  -50,  -40,  -49,  -22,  -32,
          -1,   -3,  -31,  -38,  -50,  -21,  -36,  -44,
         -44,  -32,  -36,  -41,  -45,  -35,  -37,  -30,
    };

    // In endgame with few pieces, king becomes powerful
    // Incentivize king moving toward center
    constexpr int KING_EG[64] = {
         -36,  -21,   -7,  -20,  -20,   -7,  -21,  -36,
         -12,   -2,    7,   19,   19,    7,   -2,  -12,
         -19,   -3,   14,   14,   14,   14,   -3,  -19,
          -7,    6,   25,   22,   22,   25,    6,   -7,
          -4,    4,   28,   35,   35,   28,    4,   -4,
          15,   20,   33,   29,   29,   33,   20,   15,
         -21,   -3,   31,   26,   26,   31,   -3,  -21,
         -89,  -14,  -18,  -13,  -13,  -18,  -14,  -89,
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
