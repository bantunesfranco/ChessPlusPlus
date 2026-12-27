#pragma once

#include <array>
#include <random>

#include "chess/types.hpp"

namespace chess::internal {

    /// Random numbers that are XORed together to form a position's hash.
    /// Every feature of a position has one; toggling it twice removes it.
    class ZobristHasher {
    private:
        std::array<std::array<Hash, 64>, 12> piece_hashes{};   // [piece][square]
        std::array<Hash, 16> castle_hashes{};                  // [castle_rights]
        std::array<Hash, 8> en_passant_hashes{};               // [en_passant_file]
        Hash black_move_hash;

    public:
        ZobristHasher() {
            // Initialize with pseudo-random values (seed with fixed constant)
            std::mt19937_64 rng(0x123456789ABCDEFULL);

            for (auto& row : piece_hashes) {
                for (auto& h : row) h = rng();
            }
            for (auto& h : castle_hashes) h = rng();
            for (auto& h : en_passant_hashes) h = rng();
            black_move_hash = rng();
        }

        [[nodiscard]] Hash piece(const Piece p, const Square sq) const { return piece_hashes[(int)p][(int)sq]; }
        [[nodiscard]] Hash castling(const uint8_t rights) const { return castle_hashes[rights]; }
        [[nodiscard]] Hash en_passant(const Square sq) const { return en_passant_hashes[square_file(sq)]; }
        [[nodiscard]] Hash black_to_move() const { return black_move_hash; }
    };

    /// The one set of numbers shared by all boards
    inline const ZobristHasher& zobrist() {
        static const ZobristHasher hasher;
        return hasher;
    }

}  // namespace chess::internal
