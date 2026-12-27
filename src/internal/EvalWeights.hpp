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
        {87, 84}, {376, 280}, {377, 302}, {539, 504}, {1193, 855}, {0, 0},
    }};

    // Pawns
    inline constexpr std::array<Term, 8> PASSED_PAWN = {{  // by rank, seen from the pawn's side
        {0, 0}, {-5, 22}, {0, 18}, {-15, 49}, {6, 70}, {29, 107}, {50, 106}, {0, 0},
    }};
    inline constexpr std::array<Term, 1> ISOLATED_PAWN = {{{-18, -9}}};
    inline constexpr std::array<Term, 1> DOUBLED_PAWN = {{{-8, -31}}};

    // Pieces
    inline constexpr std::array<Term, 1> BISHOP_PAIR = {{{48, 59}}};
    inline constexpr std::array<Term, 1> ROOK_OPEN_FILE = {{{51, -2}}};
    inline constexpr std::array<Term, 1> ROOK_HALF_OPEN_FILE = {{{23, 26}}};

    // By the number of useful squares the piece can go to
    inline constexpr std::array<Term, 9> KNIGHT_MOBILITY = {{
        {-24, -87}, {-13, -47}, {-5, -15}, {1, 11}, {8, 18}, {12, 28}, {22, 25}, {27, 17},
        {30, 8},
    }};
    inline constexpr std::array<Term, 14> BISHOP_MOBILITY = {{
        {-28, -79}, {-22, -43}, {-11, -22}, {-7, -4}, {0, 12}, {1, 16}, {3, 23}, {5, 26},
        {13, 22}, {19, 22}, {29, 14}, {7, 17}, {49, -3}, {17, -3},
    }};
    inline constexpr std::array<Term, 15> ROOK_MOBILITY = {{
        {-47, -73}, {-35, -32}, {-28, -23}, {-24, -11}, {-20, 5}, {-15, 8}, {-13, 17}, {-5, 17},
        {-5, 25}, {10, 21}, {14, 24}, {28, 22}, {34, 11}, {26, 23}, {121, -31},
    }};
    inline constexpr std::array<Term, 28> QUEEN_MOBILITY = {{
        {-5, -38}, {-12, -49}, {-18, -50}, {-11, -88}, {-11, -62}, {-12, -41}, {-8, -20}, {-5, -23},
        {-3, -4}, {0, 17}, {2, 25}, {0, 33}, {2, 50}, {3, 52}, {-3, 59}, {2, 66},
        {9, 65}, {25, 56}, {29, 49}, {43, 41}, {58, 32}, {55, 3}, {41, 17}, {60, -22},
        {27, -2}, {21, -83}, {5, -5}, {-16, -152},
    }};

    /// By how strongly at least two pieces attack the squares around the enemy king
    inline constexpr std::array<Term, 40> KING_ATTACK = {{
        {0, 0}, {0, 0}, {1, 0}, {2, 0}, {15, -24}, {29, 2}, {25, -23}, {20, 3},
        {47, -28}, {37, 22}, {74, -36}, {65, -16}, {29, 24}, {76, -27}, {63, 0}, {79, 8},
        {83, -27}, {95, 25}, {99, -4}, {103, 12}, {118, 8}, {114, -10}, {138, 10}, {146, 11},
        {176, 9}, {161, -1}, {179, 8}, {195, 12}, {193, -1}, {219, -2}, {228, 0}, {242, -1},
        {258, 2}, {274, 1}, {296, 3}, {301, -1}, {300, 0}, {299, -2}, {303, 1}, {302, 0},
    }};

}  // namespace chess::internal
