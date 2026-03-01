#pragma once

#include <array>
#include <random>

#include "types.hpp"
#include "internal/Bitboard.hpp"

namespace chess
{
    class ZobristHasher {
    private:
        static inline std::array<std::array<Hash, 64>, 12> piece_hashes{};   // [piece][square]
        static inline std::array<Hash, 16> castle_hashes{};                  // [castle_rights]
        static inline std::array<Hash, 8> en_passant_hashes{};               // [en_passant_file] (no hash if none)
        static inline Hash black_move_hash;

    public:
        ZobristHasher() {
            // Initialize with pseudo-random values (seed with fixed constant)
            std::mt19937_64 rng(0x123456789ABCDEFULL);
            std::uniform_int_distribution<Hash> dist;

            for (auto& row : piece_hashes) {
                for (auto& h : row) h = dist(rng);
            }
            for (auto& h : castle_hashes) h = dist(rng);
            for (auto& h : en_passant_hashes) h = dist(rng);
            black_move_hash = dist(rng);
        }

        [[nodiscard]] static Hash compute(const Position& pos)
        {
            Hash h = 0;

            // Hash pieces
            for (const auto color : COLORS) {
                for (const auto piece : PIECE_TYPES) {
                    Bitboard bb = pos.pieces[color][piece];
                    while (bb) {
                        const int sq = internal::lsb(bb);
                        h ^= piece_hashes[color * 6 + piece][sq];
                        bb &= bb - 1;  // Clear LSB
                    }
                }
            }

            // Hash castle rights
            h ^= castle_hashes[pos.castle_rights];

            // Hash en passant
            if (pos.en_passant_square)
                h ^= en_passant_hashes[pos.en_passant_square.value() % 8];

            // Hash side to move
            if (pos.side_to_move == BLACK)
                h ^= black_move_hash;

            return h;
        }

        [[nodiscard]] static Hash update(
            Hash h,
            const Move& move,
            const Piece moved_piece, const std::optional<Piece> captured_piece,
            const uint8_t old_castle_rights, const uint8_t new_castle_rights,
            const std::optional<Square> old_en_passant, const std::optional<Square> new_en_passant
        )
        {
            // Remove piece from source
            {
                const int idx = moved_piece.color * 6 + moved_piece.type;
                h ^= piece_hashes[idx][move.from()];
            }

            // Handle promotion
            if (move.flag() == MoveFlag::PROMOTION) {
                const int idx = moved_piece.color * 6 + move.promotion();
                h ^= piece_hashes[idx][move.to()];
            }
            else {
                const int idx = moved_piece.color * 6 + moved_piece.type;
                h ^= piece_hashes[idx][move.to()];
            }

            // Handle capture
            if (captured_piece) {
                const int idx = captured_piece->color * 6 + captured_piece->type;
                h ^= piece_hashes[idx][move.to()];
            }

            // Handle en passant capture
            if (move.flag() == MoveFlag::EN_PASSANT) {
                const Piece captured_pawn = {COLORS[moved_piece.color ^ 1], PAWN};

                const int offset = (moved_piece.color == WHITE) ? -8 : +8;
                const Square captured_sq = SQUARES[move.to() + offset];

                const int idx = captured_pawn.color * 6 + captured_pawn.type;
                h ^= piece_hashes[idx][captured_sq];
            }

            // Handle castling rook movement
            if (move.flag() == MoveFlag::CASTLING) {
                const Piece rook = {moved_piece.color, ROOK};

                Square rook_from, rook_to;
                if (move.to() == G1) {
                    rook_from = H1;
                    rook_to = F1;
                } else if (move.to() == C1) {
                    rook_from = A1;
                    rook_to = D1;
                } else if (move.to() == G8) {
                    rook_from = H8;
                    rook_to = F8;
                } else {
                    rook_from = A8;
                    rook_to = D8;
                }

                const int idx = rook.color * 6 + rook.type;
                h ^= piece_hashes[idx][rook_from];
                h ^= piece_hashes[idx][rook_to];
            }

            // Update castle rights
            if (old_castle_rights != new_castle_rights) {
                h ^= castle_hashes[old_castle_rights];
                h ^= castle_hashes[new_castle_rights];
            }

            // Remove old EP hash
            if (old_en_passant)
                h ^= en_passant_hashes[old_en_passant.value() % 8];

            // Add new EP hash
            if (new_en_passant)
                h ^= en_passant_hashes[new_en_passant.value() % 8];

            // Side to move ALWAYS changes
            h ^= black_move_hash;

            return h;
        }

        [[nodiscard]] static Hash toggle_side_to_move(Hash h) {
            return h ^ black_move_hash;
        }
    };

}
