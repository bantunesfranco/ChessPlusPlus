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
        {88, 85}, {352, 275}, {364, 282}, {498, 490}, {1100, 744}, {0, 0},
    }};

    // Pawns
    inline constexpr std::array<Term, 8> PASSED_PAWN = {{  // by rank, seen from the pawn's side
        {0, 0}, {15, 9}, {-7, 17}, {0, 34}, {10, 58}, {47, 68}, {79, 76}, {0, 0},
    }};
    inline constexpr std::array<Term, 1> ISOLATED_PAWN = {{{-14, -9}}};
    inline constexpr std::array<Term, 1> DOUBLED_PAWN = {{{-9, -24}}};

    // Pieces
    inline constexpr std::array<Term, 1> BISHOP_PAIR = {{{30, 46}}};
    inline constexpr std::array<Term, 1> ROOK_OPEN_FILE = {{{36, 4}}};
    inline constexpr std::array<Term, 1> ROOK_HALF_OPEN_FILE = {{{19, 14}}};

    // By the number of useful squares the piece can go to
    inline constexpr std::array<Term, 9> KNIGHT_MOBILITY = {{
        {-24, -51}, {-13, -40}, {-8, -15}, {-4, -2}, {5, 10}, {11, 19}, {17, 18}, {20, 18},
        {29, -3},
    }};
    inline constexpr std::array<Term, 14> BISHOP_MOBILITY = {{
        {-30, -62}, {-19, -48}, {-11, -17}, {-8, -5}, {-3, 10}, {2, 9}, {1, 24}, {4, 24},
        {13, 25}, {15, 25}, {17, 23}, {21, 23}, {50, -35}, {10, -18},
    }};
    inline constexpr std::array<Term, 15> ROOK_MOBILITY = {{
        {-41, -55}, {-29, -38}, {-26, -33}, {-17, -19}, {-14, -6}, {-11, 4}, {-8, 13}, {0, 9},
        {-1, 20}, {12, 18}, {8, 21}, {23, 18}, {25, 24}, {20, 17}, {61, -3},
    }};
    inline constexpr std::array<Term, 28> QUEEN_MOBILITY = {{
        {-21, -35}, {-18, -48}, {-18, -46}, {-18, -64}, {-14, -48}, {-12, -23}, {-8, -21}, {-4, -22},
        {1, -19}, {1, -5}, {3, 14}, {5, 32}, {3, 39}, {4, 45}, {4, 51}, {10, 53},
        {12, 59}, {23, 55}, {31, 48}, {34, 36}, {42, 31}, {42, -8}, {36, 14}, {42, -37},
        {17, -15}, {5, -106}, {4, -7}, {-19, -157},
    }};

    /// By how strongly at least two pieces attack the squares around the enemy king
    inline constexpr std::array<Term, 40> KING_ATTACK = {{
        {0, 0}, {0, 0}, {1, 0}, {2, 0}, {18, -16}, {25, 5}, {35, -35}, {24, -1},
        {58, -35}, {26, 20}, {54, -25}, {57, -27}, {39, 12}, {63, -20}, {51, 6}, {76, 3},
        {77, -22}, {87, 22}, {82, -7}, {104, 11}, {111, 6}, {124, -8}, {141, 14}, {139, 4},
        {159, 8}, {158, -1}, {175, 6}, {188, 10}, {198, 1}, {222, 4}, {223, -2}, {244, 1},
        {259, 2}, {273, 0}, {295, 4}, {299, -1}, {300, 0}, {300, -1}, {302, 1}, {301, 0},
    }};

}  // namespace chess::internal
