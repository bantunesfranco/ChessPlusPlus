#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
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
        static constexpr int UNKNOWN = -1;

        /// A number for two moves in a row, each given as a number that is negative if unknown
        static int moves_key(const int before, const int last) {
            if (before < 0 || last < 0) return UNKNOWN;
            return (int)(((uint32_t)before * 1024 + (uint32_t)last) * 2654435769U >> 16);
        }

        /// The evaluation, moved by what was learned. 0 is left alone: it is a known draw.
        /// last_moves stands for the two moves that led here, see moves_key().
        [[nodiscard]] Score correct(const Position& pos, const Score evaluation, const int last_moves = UNKNOWN) const {
            if (evaluation == 0) return 0;
            return evaluation + total(entries(pos, last_moves)) / PRECISION;
        }

        /// A search of this depth found the score of a position that was evaluated like this
        void learn(const Position& pos, const Score evaluation, const Score found, const int depth,
                   const int last_moves = UNKNOWN) {
            const Entries found_in = entries(pos, last_moves);
            // A moving average, in which deeper searches count more
            const int weight = std::min(depth + 1, MAX_WEIGHT);
            const int error = std::clamp(found - evaluation, -4 * MAX_CORRECTION, 4 * MAX_CORRECTION) * PRECISION;
            // They share what is left to explain, so that together they do not correct too much
            const int change = (error - total(found_in)) * weight / WEIGHT_SCALE;
            for (const size_t entry : found_in) {
                if (entry == NOWHERE) continue;
                corrections[entry] = (int16_t)std::clamp(corrections[entry] + change, -LIMIT, LIMIT);
            }
        }

        void clear() { std::ranges::fill(corrections, 0); }

    private:
        static constexpr int PRECISION = 256;
        static constexpr int MAX_WEIGHT = 16;
        static constexpr int WEIGHT_SCALE = 256;
        static constexpr int LIMIT = MAX_CORRECTION * PRECISION;
        static_assert(LIMIT <= INT16_MAX);
        static constexpr size_t SIZE = 1 << 14;  // of each table, for each side to move

        static constexpr size_t MOVES_SIZE = 1 << 16;

        /// Places for the pawn structure, for the pieces of either side and for the last moves. The
        /// very last place stays empty, for when the moves are unknown.
        using Entries = std::array<size_t, 4>;
        static constexpr size_t NOWHERE = 6 * SIZE + MOVES_SIZE;

        static Entries entries(const Position& pos, const int last_moves) {
            const size_t moves = last_moves == UNKNOWN ? NOWHERE : 6 * SIZE + (size_t)last_moves;
            return {pawns(pos), 2 * SIZE + pieces(pos, Color::WHITE), 4 * SIZE + pieces(pos, Color::BLACK), moves};
        }

        [[nodiscard]] int total(const Entries& entries) const {
            int sum = 0;
            for (const size_t entry : entries) sum += corrections[entry];
            return std::clamp(sum, -LIMIT, LIMIT);
        }

        static size_t pieces(const Position& pos, const Color color) {
            Hash mixed = 0;
            for (int type = (int)PieceType::KNIGHT; type <= (int)PieceType::KING; ++type) {
                mixed = (mixed ^ pos.pieces[(int)color][type]) * 0x9E3779B97F4A7C15ULL;
                mixed ^= mixed >> 32;
            }
            return (mixed * 0xD6E8FEB86659FD93ULL >> 50) * 2 + (size_t)pos.side_to_move;
        }

        static size_t pawns(const Position& pos) {
            const Hash white = pos.pieces[0][(int)PieceType::PAWN] * 0x9E3779B97F4A7C15ULL;
            const Hash black = pos.pieces[1][(int)PieceType::PAWN] * 0xC2B2AE3D27D4EB4FULL;
            const Hash mixed = (white ^ (black >> 7) ^ (black << 57)) * 0xD6E8FEB86659FD93ULL;
            return (mixed >> 50) * 2 + (size_t)pos.side_to_move;
        }

        std::vector<int16_t> corrections = std::vector<int16_t>(NOWHERE + 1);
    };

}  // namespace chess::internal
