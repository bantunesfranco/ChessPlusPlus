#pragma once

#include <memory>

#include "types.hpp"
#include "Board.hpp"
#include "PieceSquareTables.hpp"

namespace chess {

    class Evaluator {
    public:
        Evaluator();
        explicit Evaluator(const PieceSquareTables& pst);  // copies the tables
        ~Evaluator();
        Evaluator(Evaluator&& other) noexcept;
        Evaluator& operator=(Evaluator&& other) noexcept;

        /// Evaluate position from perspective of side to move
        /// Positive = side to move winning, Negative = side to move losing
        /// Static: does not look for checkmate or stalemate
        /// @param board Position to evaluate
        /// @return Score in centipawns
        [[nodiscard]] Score evaluate(const Board& board) const;

        /// Evaluate from white's perspective (always)
        /// @return Score in centipawns (positive = white winning)
        [[nodiscard]] Score evaluate_white(const Board& board) const;

        /// Get material balance (in centipawns) from perspective of side to move
        /// Simple piece count without positional factors
        [[nodiscard]] Score material_count(const Board& board) const;

        /// Estimate phase: 0.0 (endgame) to 1.0 (midgame opening)
        [[nodiscard]] double get_phase(const Board& board) const;

    private:
        class Impl;
        std::unique_ptr<Impl> impl;
    };

}  // namespace chess
