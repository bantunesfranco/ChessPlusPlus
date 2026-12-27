#pragma once

#include <algorithm>

#include "internal/EvalWeights.hpp"
#include "internal/Position.hpp"

namespace chess::internal {

    // How strongly a piece attacks each square around the king
    inline constexpr int KNIGHT_ATTACK = 2, BISHOP_ATTACK = 2, ROOK_ATTACK = 3, QUEEN_ATTACK = 5;

    inline constexpr Bitboard FILE_A = 0x0101010101010101ULL;
    inline constexpr Bitboard FILE_H = FILE_A << 7;

    constexpr Bitboard file_of(const int sq) { return FILE_A << (sq & 7); }

    constexpr Bitboard adjacent_files(const int sq) {
        const Bitboard file = file_of(sq);
        return ((file & ~FILE_A) >> 1) | ((file & ~FILE_H) << 1);
    }

    /// All ranks in front of a square, seen from one side
    constexpr Bitboard ranks_ahead(const int sq, const Color color) {
        const int rank = sq >> 3;
        if (color == Color::BLACK) return (1ULL << (8 * rank)) - 1;
        return rank == 7 ? 0 : ~0ULL << (8 * (rank + 1));
    }

    constexpr Bitboard pawn_attacks(const Bitboard pawns, const Color color) {
        return color == Color::WHITE ? ((pawns & ~FILE_A) << 7) | ((pawns & ~FILE_H) << 9)
                                     : ((pawns & ~FILE_A) >> 9) | ((pawns & ~FILE_H) >> 7);
    }

    /// Go through everything that counts for one side. The visitor gets add(table, index)
    /// for a term from EvalWeights.hpp and add_square(type, square, color) for a piece's
    /// place. The evaluation adds them up; the tuner in tools/ records them.
    template <typename Visitor>
    void visit_terms(const Position& pos, const Color us, Visitor& visitor) {
        const Color them = opposite(us);
        const auto& pieces = pos.pieces[(int)us];
        const Bitboard our_pawns = pieces[(int)PieceType::PAWN];
        const Bitboard their_pawns = pos.pieces[(int)them][(int)PieceType::PAWN];

        // Squares that are taken or guarded by pawns are not worth much to a piece
        const Bitboard available = ~(pos.occupancy[(int)us] | pawn_attacks(their_pawns, them));
        const int king = lsb(pos.pieces[(int)them][(int)PieceType::KING]);
        const Bitboard king_zone = KING_ATTACKS[king] | (1ULL << king);
        int king_attack = 0, king_attackers = 0;

        const auto each = [&](const PieceType type, const auto& visit) {
            for (Bitboard bb = pieces[(int)type]; bb;) {
                const int sq = pop_lsb(bb);
                visitor.add(MATERIAL, (int)type);
                visitor.add_square(type, (Square)sq, us);
                visit(sq);
            }
        };
        const auto add_attacks = [&](const Bitboard attacks, const auto& mobility, const int attack_weight) {
            visitor.add(mobility, popcount(attacks & available));
            if (const Bitboard near_king = attacks & king_zone) {
                ++king_attackers;
                king_attack += attack_weight * popcount(near_king);
            }
        };

        each(PieceType::PAWN, [&](const int sq) {
            const Bitboard ahead = ranks_ahead(sq, us);
            const bool doubled = our_pawns & ahead & file_of(sq);
            if (doubled) visitor.add(DOUBLED_PAWN);
            if (!(our_pawns & adjacent_files(sq))) visitor.add(ISOLATED_PAWN);
            if (!doubled && !(their_pawns & ahead & (file_of(sq) | adjacent_files(sq))))
                visitor.add(PASSED_PAWN, us == Color::WHITE ? sq >> 3 : 7 - (sq >> 3));
        });
        each(PieceType::KNIGHT, [&](const int sq) { add_attacks(KNIGHT_ATTACKS[sq], KNIGHT_MOBILITY, KNIGHT_ATTACK); });
        each(PieceType::BISHOP, [&](const int sq) {
            add_attacks(bishop_attacks((Square)sq, pos.occupancy_all), BISHOP_MOBILITY, BISHOP_ATTACK);
        });
        each(PieceType::ROOK, [&](const int sq) {
            add_attacks(rook_attacks((Square)sq, pos.occupancy_all), ROOK_MOBILITY, ROOK_ATTACK);
            if (!(our_pawns & file_of(sq))) visitor.add(their_pawns & file_of(sq) ? ROOK_HALF_OPEN_FILE : ROOK_OPEN_FILE);
        });
        each(PieceType::QUEEN, [&](const int sq) {
            add_attacks(queen_attacks((Square)sq, pos.occupancy_all), QUEEN_MOBILITY, QUEEN_ATTACK);
        });
        each(PieceType::KING, [](int) {});

        if (popcount(pieces[(int)PieceType::BISHOP]) >= 2) visitor.add(BISHOP_PAIR);

        // One attacker alone rarely achieves anything; several together get dangerous quickly
        if (king_attackers >= 2) visitor.add(KING_ATTACK, std::min(king_attack, (int)KING_ATTACK.size() - 1));
    }

}  // namespace chess::internal
