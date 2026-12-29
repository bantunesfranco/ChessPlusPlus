#pragma once

#include <array>

#include "chess/PieceSquareTables.hpp"
#include "internal/EvalWeights.hpp"

namespace chess::internal {

    /// What every piece is worth on every square: material and the piece-square tables
    /// together, positive for White and negative for Black
    inline constexpr std::array<std::array<Term, 64>, 12> PIECE_VALUES_ON = [] {
        const std::array midgame = {PAWN_MG, KNIGHT_MG, BISHOP_MG, ROOK_MG, QUEEN_MG, KING_MG};
        const std::array endgame = {PAWN_EG, KNIGHT_EG, BISHOP_EG, ROOK_EG, QUEEN_EG, KING_EG};
        std::array<std::array<Term, 64>, 12> values{};
        for (int type = 0; type < 6; ++type)
            for (int sq = 0; sq < 64; ++sq) {
                Term value = MATERIAL[type];
                value += {midgame[type][sq], endgame[type][sq]};
                values[(int)make_piece(Color::WHITE, (PieceType)type)][sq] = value;
                values[(int)make_piece(Color::BLACK, (PieceType)type)][sq ^ 56] = Term{} - value;
            }
        return values;
    }();

}  // namespace chess::internal
