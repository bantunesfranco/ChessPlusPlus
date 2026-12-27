#pragma once

#include <vector>

#include "chess/Board.hpp"
#include "internal/Position.hpp"

namespace chess {

    class Board::Impl {
    public:
        struct HistoryEntry {
            Move move;
            internal::Position before;  // position the move was played in
        };

        internal::Position position = internal::starting_position();
        std::vector<HistoryEntry> history;
    };

    namespace internal {
        /// Lets the engine and evaluator read a board's internals
        struct BoardAccess {
            static const Board::Impl& impl(const Board& board) { return *board.impl; }
            static const Position& position(const Board& board) { return board.impl->position; }
        };
    }

}  // namespace chess
