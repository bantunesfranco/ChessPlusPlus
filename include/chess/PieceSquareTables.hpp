#pragma once

#include "types.hpp"

#include <algorithm>
#include <array>

namespace chess {

    // Bonuses for pawn placement (midgame)
    // White's perspective, for this and all tables below: the first row is rank 1
    constexpr int PAWN_MG[64] = {
           0,    0,    0,    0,    0,    0,    0,    0,
           1,   12,    2,    7,   11,   40,   31,   11,
           2,   -7,    5,    7,   17,   18,   25,    7,
          -5,    1,   20,   27,   35,   34,   11,   -6,
           0,   13,   16,   24,   38,   37,   14,   -6,
          12,   -3,   37,   44,   49,   38,   21,   18,
         117,   67,   18,   84,   46,   -2,   19,   38,
           0,    0,    0,    0,    0,    0,    0,    0,
    };

    // Bonuses for pawn placement (endgame)
    constexpr int PAWN_EG[64] = {
           0,    0,    0,    0,    0,    0,    0,    0,
          38,   36,   39,   17,   17,   39,   36,   38,
          29,   28,   22,   26,   26,   22,   28,   29,
          32,   36,   21,    8,    8,   21,   36,   32,
          42,   36,   26,    9,    9,   26,   36,   42,
          57,   58,   41,   23,   23,   41,   58,   57,
         105,  100,  119,   80,   80,  119,  100,  105,
           0,    0,    0,    0,    0,    0,    0,    0,
    };

    // Knights love the center during middlegame
    constexpr int KNIGHT_MG[64] = {
         -65,  -21,  -30,    6,  -13,  -14,   -5,  -75,
         -36,  -33,  -21,    3,    4,   -4,    2,    4,
         -32,  -12,   -1,    3,   15,   15,    7,   -2,
          -1,  -34,    8,   10,   16,   27,    3,    7,
           8,   14,   10,   29,   29,   30,   30,   25,
          -8,   12,   43,   48,   54,   83,   41,   12,
           7,   -7,    2,   21,  -17,   46,   -2,  -10,
         -87,  -11,  -38,  -15,    8,  -36,   -4,  -13,
    };

    // Endgame: knights still like center, but less critical
    constexpr int KNIGHT_EG[64] = {
         -26,  -16,   -6,  -22,  -22,   -6,  -16,  -26,
         -23,  -30,  -11,    3,    3,  -11,  -30,  -23,
         -16,   -1,    4,   20,   20,    4,   -1,  -16,
          -9,   15,   30,   28,   28,   30,   15,   -9,
           7,    3,   23,   30,   30,   23,    3,    7,
           0,   -5,   12,   18,   18,   12,   -5,    0,
           2,    3,  -12,   23,   23,  -12,    3,    2,
         -37,   -2,    1,    4,    4,    1,   -2,  -37,
    };

    // Bishops control long diagonals; prefer open positions
    constexpr int BISHOP_MG[64] = {
          -1,   14,   -7,   -2,   -2,  -16,   54,  -21,
          45,    6,    5,    6,    7,    6,   14,   27,
         -15,   17,    9,    5,    6,    1,   27,  -14,
          17,  -15,   10,    2,   19,   11,    7,    6,
          -3,   -3,  -24,   42,   36,    0,   11,    8,
         -32,   -4,    9,   26,   38,   12,   21,    0,
         -12,  -31,  -22,   -1,   -1,   -8,  -42,    3,
         -51,  -15,  -53,   -1,   -9,  -17,    2,    1,
    };

    constexpr int BISHOP_EG[64] = {
         -33,  -24,   -3,   -3,   -3,   -3,  -24,  -33,
         -14,  -18,   -1,   -4,   -4,   -1,  -18,  -14,
          -6,   -8,   14,   11,   11,   14,   -8,   -6,
         -13,   13,   14,   22,   22,   14,   13,  -13,
          -9,    7,   14,   16,   16,   14,    7,   -9,
         -10,   18,    7,   -3,   -3,    7,   18,  -10,
          -7,   11,   14,    7,    7,   14,   11,   -7,
          11,   -9,  -11,  -11,  -11,  -11,   -9,   11,
    };

    // Rooks want open files and 7th rank (behind enemy pawns)
    constexpr int ROOK_MG[64] = {
          -6,   -4,   -1,   12,   15,    8,  -12,  -14,
         -21,  -16,    5,    0,  -14,    1,   -1,  -46,
         -34,  -25,  -38,  -35,  -20,  -42,  -12,  -35,
         -11,  -20,   -8,  -20,   -2,  -13,  -38,  -14,
         -14,  -14,  -31,  -18,    6,    9,   27,    0,
          22,   39,   54,   31,   47,   54,   16,  -14,
          33,    6,   62,   78,   57,   48,  -12,   19,
           6,   17,    2,   -4,    4,   17,   12,   51,
    };

    // Endgame: rooks more flexible, centralization matters
    constexpr int ROOK_EG[64] = {
         -15,  -10,  -13,  -20,  -20,  -13,  -10,  -15,
          -8,  -12,  -20,  -10,  -10,  -20,  -12,   -8,
           3,    2,   13,    3,    3,   13,    2,    3,
           1,    4,    5,   -1,   -1,    5,    4,    1,
           9,    3,   14,    7,    7,   14,    3,    9,
          11,   -3,   -9,   -6,   -6,   -9,   -3,   11,
          13,    8,   -5,   -5,   -5,   -5,    8,   13,
          18,    8,   24,   24,   24,   24,    8,   18,
    };

    // Queens are flexible; generally centralize but not as aggressive
    constexpr int QUEEN_MG[64] = {
           0,  -19,  -10,   13,   -6,  -46,  -15,  -22,
         -16,   -5,   18,   14,   15,   13,    5,   -5,
         -21,    3,   12,   -6,   -3,   10,   14,   22,
           0,  -34,  -23,   -7,    0,   14,    8,    0,
          -4,  -28,  -24,  -12,   19,   36,   22,   16,
         -24,    5,  -16,   34,   44,   57,   42,   22,
         -20,  -28,   12,    8,   50,   50,   10,   40,
           7,   14,   47,   16,   22,    2,   19,   34,
    };

    constexpr int QUEEN_EG[64] = {
         -27,  -25,  -33,  -59,  -59,  -33,  -25,  -27,
          -6,  -50,  -71,  -46,  -46,  -71,  -50,   -6,
         -40,  -30,   -7,   13,   13,   -7,  -30,  -40,
         -12,   13,   22,   47,   47,   22,   13,  -12,
          20,   32,   41,   40,   40,   41,   32,   20,
          16,   14,   42,   36,   36,   42,   14,   16,
          -7,   28,   18,   40,   40,   18,   28,   -7,
         -19,   -5,    0,   21,   21,    0,   -5,  -19,
    };

    // During middlegame, king safety is CRITICAL
    // Incentivize staying in corner (castled position)
    constexpr int KING_MG[64] = {
          13,   61,   38,  -19,   16,   -9,   57,   41,
          11,   16,   -3,  -20,  -29,    3,   32,   18,
           3,   -5,  -11,  -41,  -67,  -25,   -2,  -16,
           2,   -5,  -54,  -88,  -42,  -87,  -41,  -44,
          -4,  -13,  -32,  -89,  -79,  -40,  -19,  -36,
         -18,  -40,  -47,  -48,  -48,  -46,  -28,  -19,
          -4,  -13,  -37,  -39,  -59,  -24,  -34,  -37,
         -42,  -31,  -37,  -44,  -47,  -37,  -33,  -25,
    };

    // In endgame with few pieces, king becomes powerful
    // Incentivize king moving toward center
    constexpr int KING_EG[64] = {
         -38,  -17,  -14,  -17,  -17,  -14,  -17,  -38,
         -10,   -4,   10,   15,   15,   10,   -4,  -10,
         -11,    8,   15,   19,   19,   15,    8,  -11,
          -6,   16,   29,   27,   27,   29,   16,   -6,
           2,   17,   29,   32,   32,   29,   17,    2,
          10,   15,   33,   35,   35,   33,   15,   10,
         -27,  -49,   33,   23,   23,   33,  -49,  -27,
         -75,   -9,  -28,  -22,  -22,  -28,   -9,  -75,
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
