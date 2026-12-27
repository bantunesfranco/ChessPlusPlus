#pragma once

#include "chess/PieceSquareTables.hpp"
#include "internal/Position.hpp"

namespace chess::internal {

    /// 0 (endgame) to 256 (all pieces on the board)
    [[nodiscard]] int game_phase(const Position& pos);

    /// Material, piece placement, pawn structure, mobility and king safety, from the
    /// perspective of the side to move
    [[nodiscard]] Score evaluate(const Position& pos, const PieceSquareTables& pst);

}  // namespace chess::internal
