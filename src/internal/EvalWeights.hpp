#pragma once

#include <array>

namespace chess::internal {

    /// A bonus for the middlegame and one for the endgame. The game phase decides how
    /// much each counts.
    struct Term {
        int mg = 0;
        int eg = 0;

        constexpr Term& operator+=(const Term other) { mg += other.mg; eg += other.eg; return *this; }
        friend constexpr Term operator*(const Term t, const int n) { return {t.mg * n, t.eg * n}; }
        friend constexpr Term operator-(const Term a, const Term b) { return {a.mg - b.mg, a.eg - b.eg}; }
    };

    // The piece-square tables are in chess/PieceSquareTables.hpp

    /// By PieceType
    inline constexpr std::array<Term, 6> MATERIAL = {{
        {84, 79}, {379, 281}, {382, 307}, {552, 507}, {1221, 871}, {0, 0},
    }};

    // Pawns
    inline constexpr std::array<Term, 8> PASSED_PAWN = {{  // by rank, seen from the pawn's side
        {0, 0}, {1, 4}, {5, 11}, {-16, 53}, {-7, 87}, {17, 127}, {54, 121}, {0, 0},
    }};
    inline constexpr std::array<Term, 1> ISOLATED_PAWN = {{{-13, -6}}};
    inline constexpr std::array<Term, 1> DOUBLED_PAWN = {{{-7, -28}}};
    inline constexpr std::array<Term, 8> CONNECTED_PAWN = {{  // by rank, protected by or next to a pawn
        {0, 0}, {3, -1}, {11, 4}, {8, 7}, {12, 14}, {38, 24}, {26, 34}, {0, 0},
    }};
    inline constexpr std::array<Term, 8> PASSED_OWN_KING = {{  // by the king's distance to the square ahead
        {-7, 7}, {-9, 30}, {-15, 6}, {-8, -9}, {-3, -20}, {11, -28}, {24, -29}, {27, -16},
    }};
    inline constexpr std::array<Term, 8> PASSED_ENEMY_KING = {{
        {-24, -31}, {16, -24}, {19, -5}, {7, 12}, {0, 24}, {1, 27}, {-18, 33}, {-30, 27},
    }};
    inline constexpr std::array<Term, 8> PASSED_BLOCKED = {{  // by rank
        {0, 0}, {-3, 15}, {-9, 16}, {-21, 0}, {1, -17}, {-32, -34}, {-29, -39}, {0, 0},
    }};

    // Pieces
    inline constexpr std::array<Term, 1> BISHOP_PAIR = {{{48, 55}}};
    inline constexpr std::array<Term, 1> ROOK_OPEN_FILE = {{{50, -4}}};
    inline constexpr std::array<Term, 1> ROOK_HALF_OPEN_FILE = {{{24, 23}}};
    inline constexpr std::array<Term, 2> OUTPOST = {{  // knight, bishop
        {16, 13}, {23, 2},
    }};

    // Attacks on enemy pieces, by the PieceType that is attacked
    inline constexpr std::array<Term, 6> THREAT_BY_PAWN = {{
        {0, 0}, {33, 25}, {35, 40}, {22, 12}, {15, 1}, {0, 0},
    }};
    inline constexpr std::array<Term, 6> THREAT_BY_MINOR = {{
        {0, 0}, {11, 23}, {28, 21}, {34, 14}, {18, 10}, {0, 0},
    }};
    inline constexpr std::array<Term, 6> THREAT_BY_ROOK = {{
        {0, 0}, {3, 26}, {9, 19}, {-1, 1}, {33, 19}, {0, 0},
    }};
    inline constexpr std::array<Term, 2> HANGING = {{  // attacked and unprotected: piece, pawn
        {11, 1}, {14, 32},
    }};

    // By the number of useful squares the piece can go to
    inline constexpr std::array<Term, 9> KNIGHT_MOBILITY = {{
        {-23, -101}, {-13, -44}, {-4, -11}, {2, 12}, {9, 20}, {13, 29}, {22, 26}, {27, 18},
        {28, 12},
    }};
    inline constexpr std::array<Term, 14> BISHOP_MOBILITY = {{
        {-26, -81}, {-21, -41}, {-10, -22}, {-6, -4}, {0, 10}, {2, 13}, {3, 21}, {6, 26},
        {14, 22}, {21, 23}, {32, 16}, {6, 21}, {44, 10}, {22, 4},
    }};
    inline constexpr std::array<Term, 15> ROOK_MOBILITY = {{
        {-47, -79}, {-36, -33}, {-30, -25}, {-25, -12}, {-21, 4}, {-16, 7}, {-14, 15}, {-6, 15},
        {-7, 25}, {9, 21}, {13, 26}, {26, 27}, {33, 17}, {25, 31}, {152, -33},
    }};
    inline constexpr std::array<Term, 28> QUEEN_MOBILITY = {{
        {-7, -42}, {-15, -51}, {-18, -53}, {-13, -101}, {-12, -66}, {-14, -46}, {-10, -19}, {-7, -24},
        {-6, -1}, {-3, 20}, {-1, 28}, {-2, 33}, {0, 51}, {1, 52}, {-4, 59}, {1, 65},
        {10, 63}, {27, 54}, {29, 48}, {47, 39}, {69, 28}, {63, 5}, {46, 18}, {74, -14},
        {35, 6}, {32, -68}, {7, -4}, {-13, -148},
    }};

    /// By how strongly at least two pieces attack the squares around the enemy king
    inline constexpr std::array<Term, 40> KING_ATTACK = {{
        {0, 0}, {0, 0}, {1, 0}, {2, 0}, {16, -22}, {28, 4}, {23, -17}, {20, 5},
        {43, -24}, {38, 23}, {80, -38}, {65, -14}, {25, 29}, {79, -29}, {68, -3}, {79, 9},
        {88, -27}, {96, 22}, {107, -9}, {103, 10}, {124, 10}, {108, -9}, {137, 7}, {148, 17},
        {185, 6}, {164, -1}, {182, 9}, {201, 14}, {190, -2}, {218, -7}, {233, 2}, {240, -3},
        {258, 2}, {275, 2}, {297, 2}, {303, -1}, {300, 0}, {298, -3}, {304, 1}, {303, 0},
    }};

}  // namespace chess::internal
