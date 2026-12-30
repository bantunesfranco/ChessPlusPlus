#pragma once

#include <algorithm>
#include <array>
#include <cstdlib>
#include <vector>

#include "internal/Position.hpp"

namespace chess::internal {

    /// Learns during the game how wrong the evaluation tends to be. The search finds out what
    /// a position is really worth; positions with the same pawns are likely to be misjudged in
    /// the same way, because pawns decide a lot and change slowly.
    class CorrectionHistory {
    public:
        static constexpr Score MAX_CORRECTION = 80;

        /// The evaluation, moved by what was learned. 0 is left alone: it is a known draw.
        [[nodiscard]] Score correct(const Position& pos, const Score evaluation) const {
            if (evaluation == 0) return 0;
            return evaluation + corrections[index(pos)] / PRECISION;
        }

        /// A search of this depth found the score of a position that was evaluated like this
        void learn(const Position& pos, const Score evaluation, const Score found, const int depth) {
            int& correction = corrections[index(pos)];
            // A moving average, in which deeper searches count more
            const int weight = std::min(depth + 1, MAX_WEIGHT);
            const int error = std::clamp(found - evaluation, -4 * MAX_CORRECTION, 4 * MAX_CORRECTION) * PRECISION;
            correction += (error - correction) * weight / WEIGHT_SCALE;
            correction = std::clamp(correction, -MAX_CORRECTION * PRECISION, MAX_CORRECTION * PRECISION);
        }

        void clear() { std::ranges::fill(corrections, 0); }

    private:
        static constexpr int PRECISION = 256;
        static constexpr int MAX_WEIGHT = 16;
        static constexpr int WEIGHT_SCALE = 256;
        static constexpr size_t SIZE = 1 << 14;  // pawn structures for each side to move

        static size_t index(const Position& pos) {
            const Hash white = pos.pieces[0][(int)PieceType::PAWN] * 0x9E3779B97F4A7C15ULL;
            const Hash black = pos.pieces[1][(int)PieceType::PAWN] * 0xC2B2AE3D27D4EB4FULL;
            const Hash mixed = (white ^ (black >> 7) ^ (black << 57)) * 0xD6E8FEB86659FD93ULL;
            return (mixed >> 50) * 2 + (size_t)pos.side_to_move;
        }

        std::vector<int> corrections = std::vector<int>(SIZE * 2);
    };

}  // namespace chess::internal
