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
        {100, 100}, {320, 320}, {330, 330}, {500, 500}, {900, 900}, {0, 0},
    }};

    // Pawns
    inline constexpr std::array<Term, 8> PASSED_PAWN = {{  // by rank, seen from the pawn's side
        {0, 0}, {0, 5}, {0, 10}, {10, 25}, {25, 45}, {45, 75}, {70, 110}, {0, 0},
    }};
    inline constexpr std::array<Term, 1> ISOLATED_PAWN = {{{-10, -15}}};
    inline constexpr std::array<Term, 1> DOUBLED_PAWN = {{{-8, -18}}};

    // Pieces
    inline constexpr std::array<Term, 1> BISHOP_PAIR = {{{25, 45}}};
    inline constexpr std::array<Term, 1> ROOK_OPEN_FILE = {{{20, 10}}};
    inline constexpr std::array<Term, 1> ROOK_HALF_OPEN_FILE = {{{10, 5}}};

    // By the number of useful squares the piece can go to
    inline constexpr std::array<Term, 9> KNIGHT_MOBILITY = {{
        {-16, -16}, {-12, -12}, {-8, -8}, {-4, -4}, {0, 0}, {4, 4}, {8, 8}, {12, 12},
        {16, 16},
    }};
    inline constexpr std::array<Term, 14> BISHOP_MOBILITY = {{
        {-24, -24}, {-20, -20}, {-16, -16}, {-12, -12}, {-8, -8}, {-4, -4}, {0, 0}, {4, 4},
        {8, 8}, {12, 12}, {16, 16}, {20, 20}, {24, 24}, {28, 28},
    }};
    inline constexpr std::array<Term, 15> ROOK_MOBILITY = {{
        {-14, -28}, {-12, -24}, {-10, -20}, {-8, -16}, {-6, -12}, {-4, -8}, {-2, -4}, {0, 0},
        {2, 4}, {4, 8}, {6, 12}, {8, 16}, {10, 20}, {12, 24}, {14, 28},
    }};
    inline constexpr std::array<Term, 28> QUEEN_MOBILITY = {{
        {-14, -28}, {-13, -26}, {-12, -24}, {-11, -22}, {-10, -20}, {-9, -18}, {-8, -16}, {-7, -14},
        {-6, -12}, {-5, -10}, {-4, -8}, {-3, -6}, {-2, -4}, {-1, -2}, {0, 0}, {1, 2},
        {2, 4}, {3, 6}, {4, 8}, {5, 10}, {6, 12}, {7, 14}, {8, 16}, {9, 18},
        {10, 20}, {11, 22}, {12, 24}, {13, 26},
    }};

    /// By how strongly at least two pieces attack the squares around the enemy king
    inline constexpr std::array<Term, 40> KING_ATTACK = {{
        {0, 0}, {0, 0}, {1, 0}, {2, 0}, {4, 0}, {6, 0}, {9, 0}, {12, 0},
        {16, 0}, {20, 0}, {25, 0}, {30, 0}, {36, 0}, {42, 0}, {49, 0}, {56, 0},
        {64, 0}, {72, 0}, {81, 0}, {90, 0}, {100, 0}, {110, 0}, {121, 0}, {132, 0},
        {144, 0}, {156, 0}, {169, 0}, {182, 0}, {196, 0}, {210, 0}, {225, 0}, {240, 0},
        {256, 0}, {272, 0}, {289, 0}, {300, 0}, {300, 0}, {300, 0}, {300, 0}, {300, 0},
    }};

}  // namespace chess::internal
