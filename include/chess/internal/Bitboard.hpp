#pragma once

#include <cassert>
#include "chess/types.hpp"

namespace chess::internal
{
    static constexpr inline Bitboard BB_EMPTY = 0ULL;
    static constexpr inline Bitboard BB_ALL = 0xFFFFFFFFFFFFFFFFULL;

    static constexpr inline Bitboard BB_A1 = 1ULL << A1;
    static constexpr inline Bitboard BB_B1 = 1ULL << B1;
    static constexpr inline Bitboard BB_C1 = 1ULL << C1;
    static constexpr inline Bitboard BB_D1 = 1ULL << D1;
    static constexpr inline Bitboard BB_E1 = 1ULL << E1;
    static constexpr inline Bitboard BB_F1 = 1ULL << F1;
    static constexpr inline Bitboard BB_G1 = 1ULL << G1;
    static constexpr inline Bitboard BB_H1 = 1ULL << H1;
    static constexpr inline Bitboard BB_A2 = 1ULL << A2;
    static constexpr inline Bitboard BB_B2 = 1ULL << B2;
    static constexpr inline Bitboard BB_C2 = 1ULL << C2;
    static constexpr inline Bitboard BB_D2 = 1ULL << D2;
    static constexpr inline Bitboard BB_E2 = 1ULL << E2;
    static constexpr inline Bitboard BB_F2 = 1ULL << F2;
    static constexpr inline Bitboard BB_G2 = 1ULL << G2;
    static constexpr inline Bitboard BB_H2 = 1ULL << H2;
    static constexpr inline Bitboard BB_A3 = 1ULL << A3;
    static constexpr inline Bitboard BB_B3 = 1ULL << B3;
    static constexpr inline Bitboard BB_C3 = 1ULL << C3;
    static constexpr inline Bitboard BB_D3 = 1ULL << D3;
    static constexpr inline Bitboard BB_E3 = 1ULL << E3;
    static constexpr inline Bitboard BB_F3 = 1ULL << F3;
    static constexpr inline Bitboard BB_G3 = 1ULL << G3;
    static constexpr inline Bitboard BB_H3 = 1ULL << H3;
    static constexpr inline Bitboard BB_A4 = 1ULL << A4;
    static constexpr inline Bitboard BB_B4 = 1ULL << B4;
    static constexpr inline Bitboard BB_C4 = 1ULL << C4;
    static constexpr inline Bitboard BB_D4 = 1ULL << D4;
    static constexpr inline Bitboard BB_E4 = 1ULL << E4;
    static constexpr inline Bitboard BB_F4 = 1ULL << F4;
    static constexpr inline Bitboard BB_G4 = 1ULL << G4;
    static constexpr inline Bitboard BB_H4 = 1ULL << H4;
    static constexpr inline Bitboard BB_A5 = 1ULL << A5;
    static constexpr inline Bitboard BB_B5 = 1ULL << B5;
    static constexpr inline Bitboard BB_C5 = 1ULL << C5;
    static constexpr inline Bitboard BB_D5 = 1ULL << D5;
    static constexpr inline Bitboard BB_E5 = 1ULL << E5;
    static constexpr inline Bitboard BB_F5 = 1ULL << F5;
    static constexpr inline Bitboard BB_G5 = 1ULL << G5;
    static constexpr inline Bitboard BB_H5 = 1ULL << H5;
    static constexpr inline Bitboard BB_A6 = 1ULL << A6;
    static constexpr inline Bitboard BB_B6 = 1ULL << B6;
    static constexpr inline Bitboard BB_C6 = 1ULL << C6;
    static constexpr inline Bitboard BB_D6 = 1ULL << D6;
    static constexpr inline Bitboard BB_E6 = 1ULL << E6;
    static constexpr inline Bitboard BB_F6 = 1ULL << F6;
    static constexpr inline Bitboard BB_G6 = 1ULL << G6;
    static constexpr inline Bitboard BB_H6 = 1ULL << H6;
    static constexpr inline Bitboard BB_A7 = 1ULL << A7;
    static constexpr inline Bitboard BB_B7 = 1ULL << B7;
    static constexpr inline Bitboard BB_C7 = 1ULL << C7;
    static constexpr inline Bitboard BB_D7 = 1ULL << D7;
    static constexpr inline Bitboard BB_E7 = 1ULL << E7;
    static constexpr inline Bitboard BB_F7 = 1ULL << F7;
    static constexpr inline Bitboard BB_G7 = 1ULL << G7;
    static constexpr inline Bitboard BB_H7 = 1ULL << H7;
    static constexpr inline Bitboard BB_A8 = 1ULL << A8;
    static constexpr inline Bitboard BB_B8 = 1ULL << B8;
    static constexpr inline Bitboard BB_C8 = 1ULL << C8;
    static constexpr inline Bitboard BB_D8 = 1ULL << D8;
    static constexpr inline Bitboard BB_E8 = 1ULL << E8;
    static constexpr inline Bitboard BB_F8 = 1ULL << F8;
    static constexpr inline Bitboard BB_G8 = 1ULL << G8;
    static constexpr inline Bitboard BB_H8 = 1ULL << H8;

    static constexpr inline std::array BB_SQUARES = {
        BB_A1, BB_B1, BB_C1, BB_D1, BB_E1, BB_F1, BB_G1, BB_H1,
        BB_A2, BB_B2, BB_C2, BB_D2, BB_E2, BB_F2, BB_G2, BB_H2,
        BB_A3, BB_B3, BB_C3, BB_D3, BB_E3, BB_F3, BB_G3, BB_H3,
        BB_A4, BB_B4, BB_C4, BB_D4, BB_E4, BB_F4, BB_G4, BB_H4,
        BB_A5, BB_B5, BB_C5, BB_D5, BB_E5, BB_F5, BB_G5, BB_H5,
        BB_A6, BB_B6, BB_C6, BB_D6, BB_E6, BB_F6, BB_G6, BB_H6,
        BB_A7, BB_B7, BB_C7, BB_D7, BB_E7, BB_F7, BB_G7, BB_H7,
        BB_A8, BB_B8, BB_C8, BB_D8, BB_E8, BB_F8, BB_G8, BB_H8
    };

    static constexpr inline Bitboard BB_CORNERS  = BB_A1 | BB_H1 | BB_A8 | BB_H8;
    static constexpr inline Bitboard BB_CENTER   = BB_D4 | BB_E4 | BB_D5 | BB_E5;

    static constexpr inline Bitboard BB_LIGHT_SQUARES = 0x55AA55AA55AA55AAULL;
    static constexpr inline Bitboard BB_DARK_SQUARES  = 0xAA55AA55AA55AA55ULL;

    static constexpr inline Bitboard BB_FILE_A = 0x0101010101010101ULL << FILE_A;
    static constexpr inline Bitboard BB_FILE_B = 0x0101010101010101ULL << FILE_B;
    static constexpr inline Bitboard BB_FILE_C = 0x0101010101010101ULL << FILE_C;
    static constexpr inline Bitboard BB_FILE_D = 0x0101010101010101ULL << FILE_D;
    static constexpr inline Bitboard BB_FILE_E = 0x0101010101010101ULL << FILE_E;
    static constexpr inline Bitboard BB_FILE_F = 0x0101010101010101ULL << FILE_F;
    static constexpr inline Bitboard BB_FILE_G = 0x0101010101010101ULL << FILE_G;
    static constexpr inline Bitboard BB_FILE_H = 0x0101010101010101ULL << FILE_H;

    static constexpr inline std::array BB_FILES = {
        BB_FILE_A, BB_FILE_B, BB_FILE_C, BB_FILE_D,
        BB_FILE_E, BB_FILE_F, BB_FILE_G, BB_FILE_H
    };

    static constexpr inline Bitboard BB_RANK_1 = 0xFFULL << (8ULL * RANK_1);
    static constexpr inline Bitboard BB_RANK_2 = 0xFFULL << (8ULL * RANK_2);
    static constexpr inline Bitboard BB_RANK_3 = 0xFFULL << (8ULL * RANK_3);
    static constexpr inline Bitboard BB_RANK_4 = 0xFFULL << (8ULL * RANK_4);
    static constexpr inline Bitboard BB_RANK_5 = 0xFFULL << (8ULL * RANK_5);
    static constexpr inline Bitboard BB_RANK_6 = 0xFFULL << (8ULL * RANK_6);
    static constexpr inline Bitboard BB_RANK_7 = 0xFFULL << (8ULL * RANK_7);
    static constexpr inline Bitboard BB_RANK_8 = 0xFFULL << (8ULL * RANK_8);

    static constexpr inline std::array BB_RANKS = {
        BB_RANK_1, BB_RANK_2, BB_RANK_3, BB_RANK_4,
        BB_RANK_5, BB_RANK_6, BB_RANK_7, BB_RANK_8
    };

    static constexpr inline Bitboard BB_BACKRANKS = BB_RANK_1 | BB_RANK_8;

    // -------------------------------------------------------------------------
    // Bit operations
    // -------------------------------------------------------------------------

    [[nodiscard]] constexpr bool get_bit(const Bitboard bb, const Square sq) {
        return (bb >> sq) & 1ULL;
    }

    constexpr void toggle_bit(Bitboard& bb, const Square sq) {
        bb ^= (1ULL << sq);
    }

    [[nodiscard]] constexpr Bitboard set_bit(const Bitboard bb, const Square sq) {
        return bb | (1ULL << sq);
    }

    [[nodiscard]] constexpr Bitboard clear_bit(const Bitboard bb, const Square sq) {
        return bb & ~(1ULL << sq);
    }

    [[nodiscard]] inline int popcount(const Bitboard bb) {
        return __builtin_popcountll(bb);
    }

    [[nodiscard]] inline int lsb(const Bitboard bb) {
        assert(bb != 0);
        return __builtin_ctzll(bb);
    }

    [[nodiscard]] inline int msb(const Bitboard bb) {
        assert(bb != 0);
        return 63 - __builtin_clzll(bb);
    }

    [[nodiscard]] inline int pop_lsb(Bitboard& bb) {
        const int idx = lsb(bb);
        bb &= bb - 1;
        return idx;
    }

    // -------------------------------------------------------------------------
    // Flip / mirror utilities
    // -------------------------------------------------------------------------

    [[nodiscard]] inline Bitboard flip_vertical(Bitboard bb) {
        bb = ((bb >>  8) & 0x00ff00ff00ff00ffULL) | ((bb & 0x00ff00ff00ff00ffULL) <<  8);
        bb = ((bb >> 16) & 0x0000ffff0000ffffULL) | ((bb & 0x0000ffff0000ffffULL) << 16);
        bb =  (bb >> 32)                          | ((bb & 0x00000000ffffffffULL) << 32);
        return bb;
    }

    [[nodiscard]] inline Bitboard flip_horizontal(Bitboard bb) {
        bb = ((bb >> 1) & 0x5555555555555555ULL) | ((bb & 0x5555555555555555ULL) << 1);
        bb = ((bb >> 2) & 0x3333333333333333ULL) | ((bb & 0x3333333333333333ULL) << 2);
        bb = ((bb >> 4) & 0x0f0f0f0f0f0f0f0fULL) | ((bb & 0x0f0f0f0f0f0f0f0fULL) << 4);
        return bb;
    }

    [[nodiscard]] inline Bitboard flip_diagonal(Bitboard bb) {
        Bitboard t = (bb ^ (bb << 28)) & 0x0f0f0f0f00000000ULL;
        bb = bb ^ t ^ (t >> 28);
        t  = (bb ^ (bb << 14)) & 0x3333000033330000ULL;
        bb = bb ^ t ^ (t >> 14);
        t  = (bb ^ (bb <<  7)) & 0x5500550055005500ULL;
        bb = bb ^ t ^ (t >>  7);
        return bb;
    }

    [[nodiscard]] inline Bitboard flip_anti_diagonal(Bitboard bb) {
        Bitboard t = bb ^ (bb << 36);
        bb = bb ^ ((t ^ (bb >> 36)) & 0xf0f0f0f00f0f0f0fULL);
        t  = (bb ^ (bb << 18)) & 0xcccc0000cccc0000ULL;
        bb = bb ^ t ^ (t >> 18);
        t  = (bb ^ (bb <<  9)) & 0xaa00aa00aa00aa00ULL;
        bb = bb ^ t ^ (t >>  9);
        return bb;
    }

    // -------------------------------------------------------------------------
    // Sliding piece attacks (classical fill)
    // -------------------------------------------------------------------------

    [[nodiscard]] inline Bitboard rook_attacks(const Square sq, const Bitboard occupancy) {
        Bitboard attacks = 0;
        const int file = sq & 7, rank = sq >> 3;

        for (int r = rank + 1; r < 8; ++r) {
            const int t = file + (r << 3);
            attacks |= 1ULL << t;
            if (occupancy & (1ULL << t)) break;
        }
        for (int r = rank - 1; r >= 0; --r) {
            const int t = file + (r << 3);
            attacks |= 1ULL << t;
            if (occupancy & (1ULL << t)) break;
        }
        for (int f = file + 1; f < 8; ++f) {
            const int t = f + (rank << 3);
            attacks |= 1ULL << t;
            if (occupancy & (1ULL << t)) break;
        }
        for (int f = file - 1; f >= 0; --f) {
            const int t = f + (rank << 3);
            attacks |= 1ULL << t;
            if (occupancy & (1ULL << t)) break;
        }
        return attacks;
    }

    [[nodiscard]] inline Bitboard bishop_attacks(const Square sq, const Bitboard occupancy) {
        Bitboard attacks = 0;
        const int file = sq & 7, rank = sq >> 3;

        for (int f = file+1, r = rank+1; f < 8 && r < 8; ++f, ++r) {
            const int t = f + (r << 3); attacks |= 1ULL << t;
            if (occupancy & (1ULL << t)) break;
        }
        for (int f = file-1, r = rank+1; f >= 0 && r < 8; --f, ++r) {
            const int t = f + (r << 3); attacks |= 1ULL << t;
            if (occupancy & (1ULL << t)) break;
        }
        for (int f = file+1, r = rank-1; f < 8 && r >= 0; ++f, --r) {
            const int t = f + (r << 3); attacks |= 1ULL << t;
            if (occupancy & (1ULL << t)) break;
        }
        for (int f = file-1, r = rank-1; f >= 0 && r >= 0; --f, --r) {
            const int t = f + (r << 3); attacks |= 1ULL << t;
            if (occupancy & (1ULL << t)) break;
        }
        return attacks;
    }

    [[nodiscard]] inline Bitboard queen_attacks(const Square sq, const Bitboard occupancy) {
        return rook_attacks(sq, occupancy) | bishop_attacks(sq, occupancy);
    }

    // -------------------------------------------------------------------------
    // Pawn attack helpers (for attack detection, not move generation)
    //
    // pawn_attacks_to_square_white(sq):
    //   Returns the set of squares from which a WHITE pawn could capture ONTO sq.
    //   A white pawn on X attacks X+7 (NW) and X+9 (NE), so the origins that
    //   attack sq are sq-7 (guard H-file) and sq-9 (guard A-file).
    //
    // pawn_attacks_to_square_black(sq):
    //   Returns the set of squares from which a BLACK pawn could capture ONTO sq.
    //   A black pawn on X attacks X-7 (SE) and X-9 (SW), so the origins that
    //   attack sq are sq+7 (guard A-file) and sq+9 (guard H-file).
    // -------------------------------------------------------------------------

    [[nodiscard]] inline Bitboard pawn_attacks_to_square_white(const Square sq) {
        const Bitboard sq_bb = 1ULL << static_cast<int>(sq);
        Bitboard attacks = 0ULL;
        // sq-7: origin is one rank below, one file to the RIGHT → wraps on H-file
        if ((sq_bb & BB_FILE_H) == 0) attacks |= sq_bb >> 7;
        // sq-9: origin is one rank below, one file to the LEFT  → wraps on A-file
        if ((sq_bb & BB_FILE_A) == 0) attacks |= sq_bb >> 9;
        return attacks;
    }

    [[nodiscard]] inline Bitboard pawn_attacks_to_square_black(const Square sq) {
        const Bitboard sq_bb = 1ULL << static_cast<int>(sq);
        Bitboard attacks = 0ULL;
        // sq+9: origin is one rank above, one file to the RIGHT → wraps on H-file
        if ((sq_bb & BB_FILE_H) == 0) attacks |= sq_bb << 9;
        // sq+7: origin is one rank above, one file to the LEFT  → wraps on A-file
        if ((sq_bb & BB_FILE_A) == 0) attacks |= sq_bb << 7;
        return attacks;
    }

    // -------------------------------------------------------------------------
    // Pre-computed attack tables
    // -------------------------------------------------------------------------

    static constexpr std::array<Bitboard, 64> KNIGHT_ATTACKS = []() {
        std::array<Bitboard, 64> table{};
        constexpr int offsets[8][2] = {
            {2,1},{2,-1},{-2,1},{-2,-1},{1,2},{1,-2},{-1,2},{-1,-2}
        };
        for (const auto sq : SQUARES) {
            const int f = sq & 7, r = sq >> 3;
            for (const auto& [df, dr] : offsets) {
                const int tf = f + df, tr = r + dr;
                if (tf >= 0 && tf < 8 && tr >= 0 && tr < 8)
                    table[sq] |= 1ULL << (tf + tr * 8);
            }
        }
        return table;
    }();

    static constexpr std::array<Bitboard, 64> KING_ATTACKS = []() {
        std::array<Bitboard, 64> table{};
        for (const auto sq : SQUARES) {
            const int f = sq & 7, r = sq >> 3;
            for (int df = -1; df <= 1; ++df)
                for (int dr = -1; dr <= 1; ++dr) {
                    if (df == 0 && dr == 0) continue;
                    const int tf = f + df, tr = r + dr;
                    if (tf >= 0 && tf < 8 && tr >= 0 && tr < 8)
                        table[sq] |= 1ULL << (tf + tr * 8);
                }
        }
        return table;
    }();

    // PAWN_ATTACKS[color][sq] = squares attacked BY a pawn of `color` standing ON `sq`
    static constexpr std::array<std::array<Bitboard, 64>, 2> PAWN_ATTACKS = []() {
        std::array<std::array<Bitboard, 64>, 2> table{};
        for (const auto sq : SQUARES) {
            const int f = sq & 7, r = sq >> 3;
            // White attacks upward
            if (r < 7) {
                if (f > 0) table[WHITE][sq] |= 1ULL << (sq + 7);  // NW
                if (f < 7) table[WHITE][sq] |= 1ULL << (sq + 9);  // NE
            }
            // Black attacks downward
            if (r > 0) {
                if (f > 0) table[BLACK][sq] |= 1ULL << (sq - 9);  // SW
                if (f < 7) table[BLACK][sq] |= 1ULL << (sq - 7);  // SE
            }
        }
        return table;
    }();

}  // namespace chess::internal