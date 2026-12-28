#pragma once

#include "types.hpp"

#include <algorithm>
#include <array>

namespace chess {

    // Bonuses for pawn placement (midgame)
    // White's perspective, for this and all tables below: the first row is rank 1
    constexpr int PAWN_MG[64] = {
           0,    0,    0,    0,    0,    0,    0,    0,
          12,   18,   15,    2,   16,   30,   52,   16,
           3,    3,    0,   -3,    6,    8,   28,    8,
           2,    2,   16,   26,   30,   19,   20,    0,
          10,   18,   17,   32,   39,   33,   22,   -2,
          31,    8,   34,   54,   44,   42,   27,   17,
         136,   95,    9,  108,   63,   23,    4,   51,
           0,    0,    0,    0,    0,    0,    0,    0,
    };

    // Bonuses for pawn placement (endgame)
    constexpr int PAWN_EG[64] = {
           0,    0,    0,    0,    0,    0,    0,    0,
          34,   42,   47,   48,   48,   47,   42,   34,
          24,   25,   31,   35,   35,   31,   25,   24,
          37,   35,   33,   21,   21,   33,   35,   37,
          49,   46,   37,   23,   23,   37,   46,   49,
          58,   69,   42,   24,   24,   42,   69,   58,
          99,  146,  149,  117,  117,  149,  146,   99,
           0,    0,    0,    0,    0,    0,    0,    0,
    };

    // Knights love the center during middlegame
    constexpr int KNIGHT_MG[64] = {
        -102,  -17,  -14,    1,    0,  -13,    2,  -74,
         -26,  -17,  -16,    6,   16,   11,   -9,   -4,
         -23,  -11,    0,   23,    9,   18,   16,    1,
         -15,   -4,   18,   24,   27,   32,   21,   20,
           3,    4,   16,   38,   40,   29,   27,   43,
          -2,    5,   18,   51,   63,   43,   45,   -6,
         -38,  -38,    6,   33,   11,   56,  -43,  -56,
        -110,  -22,  -52,  -26,    5,  -58,  -38,  -23,
    };

    // Endgame: knights still like center, but less critical
    constexpr int KNIGHT_EG[64] = {
         -45,  -20,   -7,  -15,  -15,   -7,  -20,  -45,
         -12,  -33,  -13,    2,    2,  -13,  -33,  -12,
          -9,   -1,    6,   26,   26,    6,   -1,   -9,
           5,   10,   26,   33,   33,   26,   10,    5,
           2,   11,   29,   32,   32,   29,   11,    2,
          -8,    4,   26,   12,   12,   26,    4,   -8,
           9,   18,   -4,   19,   19,   -4,   18,    9,
         -41,  -24,    4,   -2,   -2,    4,  -24,  -41,
    };

    // Bishops control long diagonals; prefer open positions
    constexpr int BISHOP_MG[64] = {
         -16,    0,    0,   -9,  -14,   -6,   -9,   -8,
          13,    9,   17,   -1,   18,   21,   24,    1,
          -2,   21,   11,   25,   11,   15,    7,   14,
          -1,  -17,   17,   20,   21,    9,   12,    0,
          -1,   -8,   17,   18,   14,   27,    8,   13,
           3,   19,  -16,   42,   49,   21,   30,   13,
         -17,  -29,  -14,   -6,   -7,   -2,  -54,  -30,
         -43,    6,  -56,  -17,   -9,  -70,  -46,  -33,
    };

    constexpr int BISHOP_EG[64] = {
         -13,  -22,   -8,  -13,  -13,   -8,  -22,  -13,
         -28,  -13,  -21,   -8,   -8,  -21,  -13,  -28,
          -5,   -2,    5,    6,    6,    5,   -2,   -5,
         -18,   -4,   15,   11,   11,   15,   -4,  -18,
          -8,   11,    8,   24,   24,    8,   11,   -8,
          -9,    5,   23,   -9,   -9,   23,    5,   -9,
           1,   12,   17,   14,   14,   17,   12,    1,
          24,    3,   14,    5,    5,   14,    3,   24,
    };

    // Rooks want open files and 7th rank (behind enemy pawns)
    constexpr int ROOK_MG[64] = {
         -10,  -11,   -5,    8,   10,   16,   -7,   -4,
         -31,   -8,  -18,  -11,  -11,    2,   -5,  -58,
         -41,  -23,  -28,  -37,  -24,  -31,   -5,  -15,
         -27,  -33,  -32,  -13,  -22,  -39,  -26,  -28,
         -17,  -17,    9,    7,   15,   24,    7,   -3,
          -9,   22,   22,   41,   49,   44,   24,    8,
           9,    9,   34,   67,   56,   52,    4,    1,
           1,    2,   24,  -24,   14,   19,   16,   18,
    };

    // Endgame: rooks more flexible, centralization matters
    constexpr int ROOK_EG[64] = {
         -21,  -14,  -22,  -23,  -23,  -22,  -14,  -21,
         -22,  -24,  -22,  -18,  -18,  -22,  -24,  -22,
          -1,   -4,    4,    4,    4,    4,   -4,   -1,
           8,   12,   19,    2,    2,   19,   12,    8,
          22,   21,   11,   12,   12,   11,   21,   22,
          21,   14,   10,   -2,   -2,   10,   14,   21,
          23,   23,   15,    4,    4,   15,   23,   23,
          15,   15,   25,   32,   32,   25,   15,   15,
    };

    // Queens are flexible; generally centralize but not as aggressive
    constexpr int QUEEN_MG[64] = {
           1,  -19,   15,   15,    2,  -39,  -53,  -55,
          -4,    9,   13,   17,   22,   16,    6,   10,
          -9,    1,    1,    3,    1,   11,   22,   15,
          -4,  -27,  -13,   -6,    2,   -8,    2,   24,
         -19,   -7,  -16,  -11,   17,   11,   14,   17,
         -21,  -11,   -5,    1,   56,   50,   30,   11,
         -26,  -31,   -3,    1,   24,   39,    1,   40,
           1,    4,   40,   20,   44,   46,   35,   58,
    };

    constexpr int QUEEN_EG[64] = {
         -44,  -34,  -70,  -67,  -67,  -70,  -34,  -44,
         -16,  -73,  -90,  -70,  -70,  -90,  -73,  -16,
         -32,  -49,   -9,  -13,  -13,   -9,  -49,  -32,
         -12,   32,   29,   45,   45,   29,   32,  -12,
          30,   45,   48,   62,   62,   48,   45,   30,
          38,   23,   45,   44,   44,   45,   23,   38,
          16,   35,   32,   51,   51,   32,   35,   16,
         -12,    7,   20,   39,   39,   20,    7,  -12,
    };

    // During middlegame, king safety is CRITICAL
    // Incentivize staying in corner (castled position)
    constexpr int KING_MG[64] = {
         -47,    4,   -1,  -46,  -17,  -44,   15,   16,
          16,  -13,   -6,  -37,  -36,  -22,    8,   35,
           8,   12,   -5,  -36,  -51,  -23,   11,    1,
           8,   14,  -45,  -78,  -50,  -55,   -8,  -60,
          12,    2,  -49,  -84,  -97,  -60,  -25,  -34,
          -8,  -29,  -44,  -52,  -53,  -59,  -27,  -45,
           0,    5,  -29,  -48,  -63,  -24,  -39,  -63,
         -58,  -38,  -37,  -41,  -51,  -33,  -45,  -46,
    };

    // In endgame with few pieces, king becomes powerful
    // Incentivize king moving toward center
    constexpr int KING_EG[64] = {
         -39,  -33,  -11,  -29,  -29,  -11,  -33,  -39,
         -24,  -14,   -1,    3,    3,   -1,  -14,  -24,
         -17,  -13,    0,   11,   11,    0,  -13,  -17,
         -12,  -12,   15,   24,   24,   15,  -12,  -12,
          14,   11,   40,   44,   44,   40,   11,   14,
          26,   40,   47,   53,   53,   47,   40,   26,
         -32,   37,   20,   42,   42,   20,   37,  -32,
        -130,  -15,   -4,    7,    7,   -4,  -15, -130,
    };

    class PieceSquareTables {
    private:
        struct Values {
            int midgame;
            int endgame;
        };
        std::array<std::array<Values, 64>, 6> tables;  // [piece_type][square], seen from White

        [[nodiscard]] const Values& values(const PieceType pt, const Square sq, const Color c) const {
            return tables[(int)pt][c == Color::WHITE ? (int)sq : (int)sq ^ 56];  // flip the rank, not the file
        }

    public:
        PieceSquareTables() {
            const auto fill = [&](const PieceType type, const int (&midgame)[64], const int (&endgame)[64]) {
                for (int sq = 0; sq < 64; ++sq) tables[(int)type][sq] = {midgame[sq], endgame[sq]};
            };
            fill(PieceType::PAWN, PAWN_MG, PAWN_EG);
            fill(PieceType::KNIGHT, KNIGHT_MG, KNIGHT_EG);
            fill(PieceType::BISHOP, BISHOP_MG, BISHOP_EG);
            fill(PieceType::ROOK, ROOK_MG, ROOK_EG);
            fill(PieceType::QUEEN, QUEEN_MG, QUEEN_EG);
            fill(PieceType::KING, KING_MG, KING_EG);
        }

        [[nodiscard]] int get_midgame_value(const PieceType pt, const Square sq, const Color c) const {
            return values(pt, sq, c).midgame;
        }

        [[nodiscard]] int get_endgame_value(const PieceType pt, const Square sq, const Color c) const {
            return values(pt, sq, c).endgame;
        }

        [[nodiscard]] int get_value(const PieceType pt, const Square sq, const Color c, const int phase) const {
            // Interpolate between midgame and endgame, phase ranges from 0 (endgame) to 256 (midgame)
            const int mg_score = get_midgame_value(pt, sq, c);
            const int eg_score = get_endgame_value(pt, sq, c);
            return (mg_score * phase + eg_score * (256 - phase)) / 256;
        }
    };
}
