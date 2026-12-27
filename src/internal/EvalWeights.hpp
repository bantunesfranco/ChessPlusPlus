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
        {79, 99}, {398, 348}, {417, 383}, {582, 636}, {1388, 1073}, {0, 0},
    }};

    // Pawns
    inline constexpr std::array<Term, 8> PASSED_PAWN = {{  // by rank, seen from the pawn's side
        {0, 0}, {5, -16}, {-5, 1}, {-22, 55}, {-15, 101}, {10, 145}, {68, 167}, {0, 0},
    }};
    inline constexpr std::array<Term, 1> ISOLATED_PAWN = {{{-12, -6}}};
    inline constexpr std::array<Term, 1> DOUBLED_PAWN = {{{-3, -33}}};
    inline constexpr std::array<Term, 8> CONNECTED_PAWN = {{  // by rank, protected by or next to a pawn
        {0, 0}, {1, 0}, {11, 12}, {14, 15}, {25, 19}, {89, 43}, {52, 76}, {0, 0},
    }};
    inline constexpr std::array<Term, 8> PASSED_OWN_KING = {{  // by the king's distance to the square ahead
        {-15, 27}, {-32, 49}, {1, 12}, {-2, -6}, {-10, -16}, {8, -26}, {28, -28}, {29, -20},
    }};
    inline constexpr std::array<Term, 8> PASSED_ENEMY_KING = {{
        {-34, -7}, {17, -53}, {24, -9}, {33, 4}, {-1, 34}, {-9, 43}, {-36, 55}, {-36, 46},
    }};
    inline constexpr std::array<Term, 8> PASSED_BLOCKED = {{  // by rank
        {0, 0}, {-24, 21}, {-30, 19}, {-43, 1}, {3, -38}, {-21, -65}, {-62, -76}, {0, 0},
    }};

    // Pieces
    inline constexpr std::array<Term, 1> BISHOP_PAIR = {{{39, 71}}};
    inline constexpr std::array<Term, 1> ROOK_OPEN_FILE = {{{45, 4}}};
    inline constexpr std::array<Term, 1> ROOK_HALF_OPEN_FILE = {{{18, 24}}};
    inline constexpr std::array<Term, 2> OUTPOST = {{  // knight, bishop
        {34, 12}, {39, -2},
    }};

    // Attacks on enemy pieces, by the PieceType that is attacked
    inline constexpr std::array<Term, 6> THREAT_BY_PAWN = {{
        {0, 0}, {46, 40}, {43, 50}, {29, 17}, {20, -1}, {0, 0},
    }};
    inline constexpr std::array<Term, 6> THREAT_BY_MINOR = {{
        {0, 0}, {14, 37}, {34, 31}, {44, 17}, {16, 23}, {0, 0},
    }};
    inline constexpr std::array<Term, 6> THREAT_BY_ROOK = {{
        {0, 0}, {9, 25}, {10, 15}, {0, 2}, {41, 23}, {0, 0},
    }};
    inline constexpr std::array<Term, 2> HANGING = {{  // attacked and unprotected: piece, pawn
        {6, 7}, {11, 39},
    }};

    // By the number of useful squares the piece can go to
    inline constexpr std::array<Term, 9> KNIGHT_MOBILITY = {{
        {-28, -116}, {-12, -50}, {-3, -6}, {4, 23}, {11, 35}, {18, 39}, {23, 42}, {26, 41},
        {42, 22},
    }};
    inline constexpr std::array<Term, 14> BISHOP_MOBILITY = {{
        {-25, -98}, {-17, -41}, {-6, -18}, {-2, -1}, {3, 11}, {6, 21}, {9, 28}, {8, 31},
        {17, 33}, {19, 33}, {32, 31}, {13, 30}, {40, 21}, {27, 14},
    }};
    inline constexpr std::array<Term, 15> ROOK_MOBILITY = {{
        {-35, -85}, {-24, -28}, {-19, -9}, {-11, -1}, {-8, 11}, {-7, 22}, {-5, 25}, {-1, 30},
        {5, 38}, {8, 39}, {17, 37}, {13, 46}, {17, 50}, {19, 47}, {116, 11},
    }};
    inline constexpr std::array<Term, 28> QUEEN_MOBILITY = {{
        {-5, -45}, {-9, -65}, {-6, -66}, {-4, -97}, {-4, -63}, {-2, -26}, {-1, -9}, {2, 2},
        {4, 12}, {5, 28}, {7, 33}, {4, 61}, {5, 72}, {6, 75}, {11, 81}, {8, 80},
        {16, 74}, {21, 73}, {32, 66}, {45, 47}, {65, 29}, {75, 17}, {54, 20}, {81, -8},
        {35, 4}, {39, -58}, {8, -3}, {-9, -141},
    }};

    /// By how strongly at least two pieces attack the squares around the enemy king
    inline constexpr std::array<Term, 40> KING_ATTACK = {{
        {0, 0}, {0, 0}, {1, 0}, {2, 0}, {27, -17}, {20, 13}, {32, -11}, {16, 2},
        {39, -20}, {34, 19}, {80, -25}, {62, -15}, {26, 26}, {71, -27}, {68, -3}, {71, 11},
        {90, -28}, {69, 23}, {92, 5}, {89, 15}, {127, 5}, {120, -8}, {128, 7}, {155, 15},
        {178, 0}, {170, 2}, {180, 7}, {198, 14}, {192, -3}, {214, -14}, {235, 3}, {242, -2},
        {257, 1}, {275, 2}, {295, 1}, {303, -1}, {299, 0}, {298, -3}, {305, 1}, {303, 0},
    }};

    /// Squares from which a piece could give check without being taken, by PieceType
    inline constexpr std::array<Term, 6> SAFE_CHECK = {{
        {0, 0}, {41, -3}, {6, 22}, {55, 2}, {19, 36}, {0, 0},
    }};

    /// By the number of squares next to the enemy king that are attacked and that only the
    /// king itself defends, if anything
    inline constexpr std::array<Term, 9> WEAK_KING_SQUARES = {{
        {-26, 4}, {-19, -4}, {-5, -4}, {18, -4}, {15, -5}, {6, -7}, {6, 3}, {6, 18},
        {0, -2},
    }};

    // For the king's file and those beside it: ranks to the nearest pawn in front of the
    // king, or 0 if there is none
    inline constexpr std::array<Term, 8> KING_SHELTER = {{  // own pawn
        {-10, 13}, {10, 5}, {8, 7}, {3, 3}, {4, -15}, {-16, 6}, {17, 16}, {0, 0},
    }};
    inline constexpr std::array<Term, 8> PAWN_STORM = {{  // enemy pawn
        {-2, 4}, {21, 30}, {-26, -3}, {5, 0}, {5, 5}, {10, 1}, {6, -4}, {0, 0},
    }};

}  // namespace chess::internal
