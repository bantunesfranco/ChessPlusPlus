#pragma once

#include "internal/Position.hpp"

namespace chess::internal {

    /// Material won or lost by a move after all captures on its target square, with both
    /// sides taking with their least valuable piece and stopping when that is better.
    /// Pins are ignored.
    [[nodiscard]] Score exchange_score(const Position& pos, Move move);

}  // namespace chess::internal
