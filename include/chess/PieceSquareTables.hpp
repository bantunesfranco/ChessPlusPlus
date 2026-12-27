#pragma once

#include "types.hpp"

#include <algorithm>
#include <array>

namespace chess {

    // Bonuses for pawn placement (midgame)
    // White's perspective, for this and all tables below: the first row is rank 1
    constexpr int PAWN_MG[64] = {
           0,    0,    0,    0,    0,    0,    0,    0,
           0,   12,    0,    5,    8,   38,   29,    8,
           6,    0,   10,   13,   22,   25,   30,   10,
          -7,   -2,   20,   28,   35,   33,    7,   -9,
          -3,   11,   19,   27,   41,   37,   10,  -10,
           8,   -1,   38,   45,   44,   32,   14,   10,
         122,   61,   29,   62,   38,   11,   22,   36,
           0,    0,    0,    0,    0,    0,    0,    0,
    };

    // Bonuses for pawn placement (endgame)
    constexpr int PAWN_EG[64] = {
           0,    0,    0,    0,    0,    0,    0,    0,
          38,   31,   37,   16,   16,   37,   31,   38,
          29,   29,   22,   25,   25,   22,   29,   29,
          33,   39,   22,    9,    9,   22,   39,   33,
          46,   41,   28,    9,    9,   28,   41,   46,
          62,   60,   42,   18,   18,   42,   60,   62,
         105,  102,  112,   79,   79,  112,  102,  105,
           0,    0,    0,    0,    0,    0,    0,    0,
    };

    // Knights love the center during middlegame
    constexpr int KNIGHT_MG[64] = {
         -58,  -23,  -28,    2,  -17,  -18,   -8,  -69,
         -39,  -32,  -23,    0,    1,   -7,   -3,   -3,
         -38,  -15,   -6,   -2,   11,   10,    3,   -9,
          -2,  -33,    4,    7,   12,   23,   -2,    6,
          12,   12,   17,   32,   30,   32,   26,   24,
          -5,   26,   44,   57,   60,   76,   56,    8,
           3,  -11,   10,   26,   -6,   46,    1,   -3,
         -70,  -13,  -28,  -15,    0,  -26,   -6,  -13,
    };

    // Endgame: knights still like center, but less critical
    constexpr int KNIGHT_EG[64] = {
         -20,  -19,  -11,  -23,  -23,  -11,  -19,  -20,
         -17,  -26,  -14,    0,    0,  -14,  -26,  -17,
         -17,   -2,    1,   17,   17,    1,   -2,  -17,
          -6,   14,   32,   28,   28,   32,   14,   -6,
           5,    7,   27,   32,   32,   27,    7,    5,
           0,   -5,   15,   20,   20,   15,   -5,    0,
           1,    2,  -11,   18,   18,  -11,    2,    1,
         -31,   -3,   -1,    1,    1,   -1,   -3,  -31,
    };

    // Bishops control long diagonals; prefer open positions
    constexpr int BISHOP_MG[64] = {
          -3,    4,   -9,   -5,   -5,  -18,   33,  -25,
          42,    5,    3,    3,    4,    3,   11,   23,
         -17,   14,    7,    2,    2,   -2,   23,  -16,
          16,  -14,    6,    6,   18,    9,    0,    6,
          -4,   -1,  -16,   48,   41,    1,   12,    0,
         -41,   -1,   10,   27,   36,   14,   22,   -5,
         -21,  -18,  -17,   -2,    0,    2,  -27,    1,
         -31,   -5,  -42,    4,  -11,  -11,    4,   -3,
    };

    constexpr int BISHOP_EG[64] = {
         -26,  -19,   -5,   -3,   -3,   -5,  -19,  -26,
         -13,  -17,   -1,   -6,   -6,   -1,  -17,  -13,
          -3,   -8,   14,   11,   11,   14,   -8,   -3,
         -12,   14,   15,   23,   23,   15,   14,  -12,
         -10,    7,   13,   16,   16,   13,    7,  -10,
          -8,   18,   10,   -1,   -1,   10,   18,   -8,
          -6,    3,    6,    6,    6,    6,    3,   -6,
          10,   -9,  -10,  -13,  -13,  -10,   -9,   10,
    };

    // Rooks want open files and 7th rank (behind enemy pawns)
    constexpr int ROOK_MG[64] = {
          -5,   -4,   -1,   11,   14,    8,  -13,  -14,
         -21,  -14,    4,   -4,  -16,    1,   -2,  -45,
         -36,  -25,  -37,  -34,  -22,  -41,  -13,  -37,
         -12,  -18,   -8,  -20,   -6,  -16,  -34,  -15,
         -10,  -11,  -24,  -14,   11,    9,   21,    2,
          25,   36,   48,   31,   39,   48,   15,   -7,
          26,    6,   61,   66,   46,   43,   -4,   20,
           9,   22,    4,   -3,   12,   10,   12,   45,
    };

    // Endgame: rooks more flexible, centralization matters
    constexpr int ROOK_EG[64] = {
         -19,  -14,  -18,  -24,  -24,  -18,  -14,  -19,
         -11,  -15,  -22,   -9,   -9,  -22,  -15,  -11,
           1,   -2,    9,    1,    1,    9,   -2,    1,
           1,    4,    6,    1,    1,    6,    4,    1,
           7,    6,   15,    6,    6,   15,    6,    7,
          10,    2,   -2,    0,    0,   -2,    2,   10,
          16,   10,    0,    3,    3,    0,   10,   16,
          19,    7,   24,   23,   23,   24,    7,   19,
    };

    // Queens are flexible; generally centralize but not as aggressive
    constexpr int QUEEN_MG[64] = {
          -6,  -17,   -8,   14,   -6,  -43,  -19,  -14,
         -11,   -5,   19,   14,   15,   11,    3,    0,
         -21,    3,   10,   -6,   -3,    9,   12,   19,
           0,  -31,  -21,   -6,    2,   14,    7,   -3,
          -7,  -24,  -22,   -4,   26,   32,   21,   15,
         -23,    4,   -8,   36,   43,   59,   37,   21,
         -20,  -26,   12,   12,   42,   47,   15,   29,
           5,    8,   35,   14,   19,   -5,   12,   27,
    };

    constexpr int QUEEN_EG[64] = {
         -21,  -22,  -30,  -56,  -56,  -30,  -22,  -21,
         -12,  -40,  -60,  -41,  -41,  -60,  -40,  -12,
         -31,  -23,    0,   13,   13,    0,  -23,  -31,
          -4,   13,   21,   41,   41,   21,   13,   -4,
          21,   28,   38,   19,   19,   38,   28,   21,
          12,   17,   32,   25,   25,   32,   17,   12,
          -3,   23,   17,   28,   28,   17,   23,   -3,
         -19,   -7,    0,   20,   20,    0,   -7,  -19,
    };

    // During middlegame, king safety is CRITICAL
    // Incentivize staying in corner (castled position)
    constexpr int KING_MG[64] = {
          14,   58,   35,  -21,   14,  -12,   55,   39,
          12,   17,   -7,  -24,  -33,    0,   30,   14,
           4,   -7,  -18,  -46,  -64,  -23,   -1,  -13,
          -8,  -11,  -37,  -75,  -40,  -57,  -40,  -32,
         -14,  -23,  -37,  -70,  -75,  -36,  -22,  -34,
         -22,  -37,  -43,  -47,  -50,  -38,  -29,  -24,
         -15,  -31,  -38,  -42,  -55,  -28,  -40,  -34,
         -39,  -35,  -39,  -47,  -48,  -38,  -34,  -27,
    };

    // In endgame with few pieces, king becomes powerful
    // Incentivize king moving toward center
    constexpr int KING_EG[64] = {
         -48,  -29,  -25,  -28,  -28,  -25,  -29,  -48,
         -16,  -11,    5,   13,   13,    5,  -11,  -16,
         -13,    5,   14,   21,   21,   14,    5,  -13,
          -8,   18,   26,   29,   29,   26,   18,   -8,
           4,   23,   31,   32,   32,   31,   23,    4,
          10,   19,   33,   32,   32,   33,   19,   10,
         -21,  -36,   29,   19,   19,   29,  -36,  -21,
         -50,   -3,  -22,  -14,  -14,  -22,   -3,  -50,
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
