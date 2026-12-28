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
        {55, 87}, {345, 398}, {369, 429}, {465, 737}, {1409, 1087}, {0, 0},
    }};

    // Pawns
    inline constexpr std::array<Term, 8> PASSED_PAWN = {{  // by rank, seen from the pawn's side
        {0, 0}, {6, -21}, {-13, 10}, {-36, 67}, {-10, 116}, {-4, 183}, {75, 168}, {0, 0},
    }};
    inline constexpr std::array<Term, 1> ISOLATED_PAWN = {{{-5, -7}}};
    inline constexpr std::array<Term, 1> DOUBLED_PAWN = {{{-7, -26}}};
    inline constexpr std::array<Term, 8> CONNECTED_PAWN = {{  // by rank, protected by or next to a pawn
        {0, 0}, {4, -2}, {15, 11}, {16, 13}, {18, 21}, {51, 47}, {77, 88}, {0, 0},
    }};
    inline constexpr std::array<Term, 8> PASSED_OWN_KING = {{  // by the king's distance to the square ahead
        {-32, 43}, {-56, 67}, {-6, 14}, {7, -12}, {8, -34}, {7, -41}, {40, -47}, {8, -38},
    }};
    inline constexpr std::array<Term, 8> PASSED_ENEMY_KING = {{
        {-60, -4}, {1, -59}, {22, -20}, {14, 1}, {6, 25}, {-9, 46}, {-29, 60}, {-28, 52},
    }};
    inline constexpr std::array<Term, 8> PASSED_BLOCKED = {{  // by rank
        {0, 0}, {-24, 33}, {-25, 29}, {-18, -13}, {-8, -33}, {-2, -78}, {-59, -94}, {0, 0},
    }};

    // Pieces
    inline constexpr std::array<Term, 1> BISHOP_PAIR = {{{19, 68}}};
    inline constexpr std::array<Term, 1> ROOK_OPEN_FILE = {{{41, -3}}};
    inline constexpr std::array<Term, 1> ROOK_HALF_OPEN_FILE = {{{15, 18}}};
    inline constexpr std::array<Term, 2> OUTPOST = {{  // knight, bishop
        {36, 16}, {29, 4},
    }};

    // Attacks on enemy pieces, by the PieceType that is attacked
    inline constexpr std::array<Term, 6> THREAT_BY_PAWN = {{
        {0, 0}, {39, 26}, {40, 46}, {32, 19}, {15, -10}, {0, 0},
    }};
    inline constexpr std::array<Term, 6> THREAT_BY_MINOR = {{
        {0, 0}, {16, 36}, {25, 27}, {32, 3}, {4, 18}, {0, 0},
    }};
    inline constexpr std::array<Term, 6> THREAT_BY_ROOK = {{
        {0, 0}, {8, 20}, {16, 16}, {3, 7}, {30, 6}, {0, 0},
    }};
    inline constexpr std::array<Term, 2> HANGING = {{  // attacked and unprotected: piece, pawn
        {-5, -7}, {1, 33},
    }};

    // By the number of useful squares the piece can go to
    inline constexpr std::array<Term, 9> KNIGHT_MOBILITY = {{
        {-49, -131}, {-32, -26}, {-18, -4}, {-11, 16}, {-3, 29}, {3, 40}, {11, 35}, {18, 32},
        {32, 13},
    }};
    inline constexpr std::array<Term, 14> BISHOP_MOBILITY = {{
        {-48, -97}, {-35, -44}, {-23, -16}, {-15, -7}, {-9, 11}, {-5, 21}, {-1, 28}, {2, 32},
        {5, 35}, {8, 35}, {19, 25}, {25, 25}, {52, 10}, {31, 12},
    }};
    inline constexpr std::array<Term, 15> ROOK_MOBILITY = {{
        {-56, -72}, {-41, -29}, {-33, -23}, {-24, -7}, {-24, 11}, {-18, 13}, {-12, 20}, {-6, 23},
        {-5, 33}, {1, 39}, {9, 39}, {-2, 52}, {6, 50}, {6, 54}, {44, 34},
    }};
    inline constexpr std::array<Term, 28> QUEEN_MOBILITY = {{
        {-25, -55}, {-24, -89}, {-22, -87}, {-19, -104}, {-15, -72}, {-16, -21}, {-12, 3}, {-7, -3},
        {-5, 15}, {-4, 38}, {-3, 46}, {-2, 52}, {3, 48}, {4, 63}, {0, 70}, {-2, 77},
        {-5, 72}, {2, 73}, {7, 64}, {33, 45}, {65, 21}, {71, -2}, {60, 25}, {100, -29},
        {43, -1}, {59, -68}, {11, -6}, {-10, -174},
    }};

    /// By how strongly at least two pieces attack the squares around the enemy king
    inline constexpr std::array<Term, 40> KING_ATTACK = {{
        {0, 0}, {0, 0}, {1, 0}, {2, 0}, {18, -6}, {11, 17}, {35, -12}, {22, -7},
        {28, -18}, {46, 8}, {72, -35}, {70, -21}, {33, 5}, {77, -33}, {74, -8}, {85, -16},
        {110, -36}, {75, 0}, {94, -20}, {101, 16}, {132, 0}, {135, -30}, {154, 5}, {160, 2},
        {191, -23}, {201, 1}, {211, 0}, {249, 14}, {225, -12}, {246, -33}, {288, 3}, {296, -8},
        {319, 2}, {342, 5}, {353, -4}, {376, -1}, {371, 0}, {367, -6}, {381, 2}, {376, 0},
    }};

    /// Squares from which a piece could give check without being taken, by PieceType
    inline constexpr std::array<Term, 6> SAFE_CHECK = {{
        {0, 0}, {56, -11}, {11, 27}, {62, -2}, {26, 26}, {0, 0},
    }};

    /// By the number of squares next to the enemy king that are attacked and that only the
    /// king itself defends, if anything
    inline constexpr std::array<Term, 9> WEAK_KING_SQUARES = {{
        {-34, 7}, {-29, 0}, {2, -8}, {17, -7}, {18, -12}, {11, -4}, {9, -2}, {5, 22},
        {2, 3},
    }};

    // For the king's file and those beside it: ranks to the nearest pawn in front of the
    // king, or 0 if there is none
    inline constexpr std::array<Term, 8> KING_SHELTER = {{  // own pawn
        {-5, 20}, {29, 9}, {27, 10}, {18, 5}, {17, -10}, {-9, -5}, {-13, 16}, {0, 0},
    }};
    inline constexpr std::array<Term, 8> PAWN_STORM = {{  // enemy pawn
        {6, -1}, {12, 47}, {-13, -5}, {8, 1}, {16, 4}, {22, -2}, {19, -2}, {0, 0},
    }};

}  // namespace chess::internal
