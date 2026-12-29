#pragma once

#include <array>
#include <vector>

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

    /// Remembers what pawn structures are worth. They change with few moves, so the search
    /// meets the same ones again and again.
    class PawnCache {
    public:
        struct Entry {
            std::array<Bitboard, 2> pawns{};   // of each color; what the entry is for
            std::array<Bitboard, 2> passed{};
            Term score;                        // White's minus Black's
        };

        [[nodiscard]] Entry& find(const Position& pos) {
            const Hash hash = pos.pieces[0][(int)PieceType::PAWN] * 0x9E3779B97F4A7C15ULL ^
                              pos.pieces[1][(int)PieceType::PAWN] * 0xC2B2AE3D27D4EB4FULL;
            return entries[(hash ^ hash >> 32) * 0xD6E8FEB86659FD93ULL >> (64 - BITS)];
        }

    private:
        static constexpr int BITS = 13;
        std::vector<Entry> entries = std::vector<Entry>(1 << BITS);  // right for no pawns at all
    };

    /// The same with the standard tables, but faster
    [[nodiscard]] Score evaluate(const Position& pos, PawnCache& cache);

}  // namespace chess::internal
