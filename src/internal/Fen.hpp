#pragma once

#include <string>

#include "internal/Position.hpp"

namespace chess::internal {

    /// @throws std::invalid_argument, see Board::load_fen
    [[nodiscard]] Position parse_fen(const std::string& fen);

    [[nodiscard]] std::string to_fen(const Position& pos);

}  // namespace chess::internal
