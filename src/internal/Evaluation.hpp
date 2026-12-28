#pragma once

#include "chess/PieceSquareTables.hpp"
#include "internal/EvalWeights.hpp"
#include "internal/Position.hpp"

namespace chess::internal {

    /// 0 (endgame) to 256 (all pieces on the board)
    [[nodiscard]] int game_phase(const Position& pos);

    /// A whole advantage, as drawish_scale() counts it
    inline constexpr int FULL_SCALE = 64;

    /// Some endgames are hard or impossible to win even with more material. How much is an
    /// advantage of this side worth, in the middlegame and endgame part of the score?
    [[nodiscard]] Term drawish_scale(const Position& pos, Color strong);

    /// Material, piece placement, pawn structure, mobility and king safety, from the
    /// perspective of the side to move
    [[nodiscard]] Score evaluate(const Position& pos, const PieceSquareTables& pst);

}  // namespace chess::internal
