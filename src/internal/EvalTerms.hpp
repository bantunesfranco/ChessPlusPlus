#pragma once

#include <algorithm>
#include <array>
#include <cstdlib>

#include "internal/EvalWeights.hpp"
#include "internal/Position.hpp"

namespace chess::internal {

    // How strongly a piece attacks each square around the king
    inline constexpr int KNIGHT_ATTACK = 2, BISHOP_ATTACK = 2, ROOK_ATTACK = 3, QUEEN_ATTACK = 5;

    inline constexpr Bitboard FILE_A = 0x0101010101010101ULL;
    inline constexpr Bitboard FILE_H = FILE_A << 7;

    constexpr Bitboard file_of(const int sq) { return FILE_A << (sq & 7); }

    inline constexpr std::array<Bitboard, 8> ADJACENT_FILES = [] {
        std::array<Bitboard, 8> files{};
        for (int file = 0; file < 8; ++file)
            files[file] = (file > 0 ? FILE_A << (file - 1) : 0) | (file < 7 ? FILE_A << (file + 1) : 0);
        return files;
    }();

    constexpr Bitboard adjacent_files(const int sq) { return ADJACENT_FILES[sq & 7]; }

    /// All ranks in front of a square, seen from one side
    constexpr Bitboard ranks_ahead(const int sq, const Color color) {
        const int first = sq & 56;
        return color == Color::BLACK ? (1ULL << first) - 1 : ~0xFFULL << first;
    }

    constexpr Bitboard pawn_attacks(const Bitboard pawns, const Color color) {
        return color == Color::WHITE ? ((pawns & ~FILE_A) << 7) | ((pawns & ~FILE_H) << 9)
                                     : ((pawns & ~FILE_A) >> 9) | ((pawns & ~FILE_H) >> 7);
    }

    /// Steps a king needs from one square to another
    inline int king_distance(const int a, const int b) {
        return std::max(std::abs((a & 7) - (b & 7)), std::abs((a >> 3) - (b >> 3)));
    }

    /// What the pieces of one side attack
    struct AttackMap {
        Bitboard pawns = 0;
        Bitboard knights = 0;
        Bitboard bishops = 0;
        Bitboard rooks = 0;
        Bitboard queens = 0;
        Bitboard all = 0;  // and the king

        [[nodiscard]] Bitboard minors() const { return knights | bishops; }
        [[nodiscard]] Bitboard without_king() const { return pawns | minors() | rooks | queens; }
    };

    /// A visitor that takes Position::piece_values instead says so with KNOWS_PIECE_VALUES
    template <typename Visitor>
    inline constexpr bool WANTS_PIECE_VALUES = !requires { Visitor::KNOWS_PIECE_VALUES; };

    /// What depends only on where the pawns of both sides stand. Returns the passed pawns.
    template <typename Visitor>
    Bitboard visit_pawn_structure(const Position& pos, const Color us, Visitor& visitor) {
        const Bitboard our_pawns = pos.pieces[(int)us][(int)PieceType::PAWN];
        const Bitboard their_pawns = pos.pieces[(int)opposite(us)][(int)PieceType::PAWN];
        const Bitboard attacked = pawn_attacks(our_pawns, us);
        Bitboard passed = 0;
        for (Bitboard bb = our_pawns; bb;) {
            const int sq = pop_lsb(bb);
            const Bitboard ahead = ranks_ahead(sq, us);
            const int rank = us == Color::WHITE ? sq >> 3 : 7 - (sq >> 3);
            const bool doubled = our_pawns & ahead & file_of(sq);
            if (doubled) visitor.add(DOUBLED_PAWN);
            if (!(our_pawns & adjacent_files(sq))) visitor.add(ISOLATED_PAWN);
            if (get_bit(attacked, (Square)sq) || (our_pawns & adjacent_files(sq) & (0xFFULL << (sq & 56))))
                visitor.add(CONNECTED_PAWN, rank);
            if (!doubled && !(their_pawns & ahead & (file_of(sq) | adjacent_files(sq)))) {
                visitor.add(PASSED_PAWN, rank);
                passed |= 1ULL << sq;
            }
        }
        return passed;
    }

    /// Everything about one side that does not depend on what the enemy pieces attack, except
    /// for the pawn structure
    template <typename Visitor>
    AttackMap visit_pieces(const Position& pos, const Color us, const Bitboard passed_pawns, Visitor& visitor) {
        const Color them = opposite(us);
        const auto& pieces = pos.pieces[(int)us];
        const Bitboard our_pawns = pieces[(int)PieceType::PAWN];
        const Bitboard their_pawns = pos.pieces[(int)them][(int)PieceType::PAWN];
        const auto rank_of = [&](const int sq) { return us == Color::WHITE ? sq >> 3 : 7 - (sq >> 3); };

        AttackMap map;
        map.pawns = map.all = pawn_attacks(our_pawns, us);

        // Squares that are taken or guarded by pawns are not worth much to a piece
        const Bitboard available = ~(pos.occupancy[(int)us] | pawn_attacks(their_pawns, them));
        const int own_king = lsb(pieces[(int)PieceType::KING]);
        const int king = lsb(pos.pieces[(int)them][(int)PieceType::KING]);
        const Bitboard king_zone = KING_ATTACKS[king] | (1ULL << king);
        int king_attack = 0, king_attackers = 0;

        const auto each = [&](const PieceType type, const auto& visit) {
            for (Bitboard bb = pieces[(int)type]; bb;) {
                const int sq = pop_lsb(bb);
                if constexpr (WANTS_PIECE_VALUES<Visitor>) {
                    visitor.add(MATERIAL, (int)type);
                    visitor.add_square(type, (Square)sq, us);
                }
                visit(sq);
            }
        };
        const auto add_attacks = [&](const Bitboard attacks, const auto& mobility, const int attack_weight) {
            map.all |= attacks;
            visitor.add(mobility, popcount(attacks & available));
            if (const Bitboard near_king = attacks & king_zone) {
                ++king_attackers;
                king_attack += attack_weight * popcount(near_king);
            }
        };
        // Protected by a pawn, in enemy territory, and no enemy pawn can ever attack it
        const auto add_outpost = [&](const int sq, const int piece) {
            const int rank = rank_of(sq);
            if (rank >= 3 && rank <= 5 && get_bit(map.pawns, (Square)sq) &&
                !(their_pawns & ranks_ahead(sq, us) & adjacent_files(sq)))
                visitor.add(OUTPOST, piece);
        };

        if constexpr (WANTS_PIECE_VALUES<Visitor>) each(PieceType::PAWN, [](int) {});
        for (Bitboard bb = passed_pawns; bb;) {
            const int sq = pop_lsb(bb);
            const int next = us == Color::WHITE ? sq + 8 : sq - 8;
            visitor.add(PASSED_OWN_KING, king_distance(own_king, next));
            visitor.add(PASSED_ENEMY_KING, king_distance(king, next));
            if (get_bit(pos.occupancy[(int)them], (Square)next)) visitor.add(PASSED_BLOCKED, rank_of(sq));
        }
        each(PieceType::KNIGHT, [&](const int sq) {
            map.knights |= KNIGHT_ATTACKS[sq];
            add_attacks(KNIGHT_ATTACKS[sq], KNIGHT_MOBILITY, KNIGHT_ATTACK);
            add_outpost(sq, 0);
        });
        each(PieceType::BISHOP, [&](const int sq) {
            const Bitboard attacks = bishop_attacks((Square)sq, pos.occupancy_all);
            map.bishops |= attacks;
            add_attacks(attacks, BISHOP_MOBILITY, BISHOP_ATTACK);
            add_outpost(sq, 1);
        });
        each(PieceType::ROOK, [&](const int sq) {
            const Bitboard attacks = rook_attacks((Square)sq, pos.occupancy_all);
            map.rooks |= attacks;
            add_attacks(attacks, ROOK_MOBILITY, ROOK_ATTACK);
            if (!(our_pawns & file_of(sq))) visitor.add(their_pawns & file_of(sq) ? ROOK_HALF_OPEN_FILE : ROOK_OPEN_FILE);
        });
        each(PieceType::QUEEN, [&](const int sq) {
            const Bitboard attacks = queen_attacks((Square)sq, pos.occupancy_all);
            map.queens |= attacks;
            add_attacks(attacks, QUEEN_MOBILITY, QUEEN_ATTACK);
        });
        each(PieceType::KING, [&](const int sq) {
            map.all |= KING_ATTACKS[sq];
            const Bitboard ahead = ranks_ahead(sq, us);
            // Ranks from the king to the nearest of some pawns in front of it, or 0
            const auto distance = [&](const Bitboard pawns) {
                if (!pawns) return 0;
                return std::abs(((us == Color::WHITE ? lsb(pawns) : msb(pawns)) >> 3) - (sq >> 3));
            };
            for (int file = std::max((sq & 7) - 1, 0); file <= std::min((sq & 7) + 1, 7); ++file) {
                visitor.add(KING_SHELTER, distance(our_pawns & ahead & file_of(file)));
                visitor.add(PAWN_STORM, distance(their_pawns & ahead & file_of(file)));
            }
        });

        if (popcount(pieces[(int)PieceType::BISHOP]) >= 2) visitor.add(BISHOP_PAIR);

        // One attacker alone rarely achieves anything; several together get dangerous quickly
        if (king_attackers >= 2) visitor.add(KING_ATTACK, std::min(king_attack, (int)KING_ATTACK.size() - 1));
        return map;
    }

    /// Enemy pieces that one side attacks
    template <typename Visitor>
    void visit_threats(const Position& pos, const Color us, const AttackMap& ours, const AttackMap& theirs, Visitor& visitor) {
        const auto& targets = pos.pieces[(int)opposite(us)];
        for (int type = (int)PieceType::KNIGHT; type <= (int)PieceType::QUEEN; ++type) {
            for (Bitboard bb = targets[type] & ours.pawns; bb; bb &= bb - 1) visitor.add(THREAT_BY_PAWN, type);
            for (Bitboard bb = targets[type] & ours.minors(); bb; bb &= bb - 1) visitor.add(THREAT_BY_MINOR, type);
            for (Bitboard bb = targets[type] & ours.rooks; bb; bb &= bb - 1) visitor.add(THREAT_BY_ROOK, type);
        }
        const Bitboard hanging = ours.all & ~theirs.all & pos.occupancy[(int)opposite(us)] &
                                 ~targets[(int)PieceType::KING];
        const Bitboard pawns = targets[(int)PieceType::PAWN];
        for (Bitboard bb = hanging & ~pawns; bb; bb &= bb - 1) visitor.add(HANGING, 0);
        for (Bitboard bb = hanging & pawns; bb; bb &= bb - 1) visitor.add(HANGING, 1);
    }

    /// Dangers to the enemy king that depend on what both sides attack
    template <typename Visitor>
    void visit_king_dangers(const Position& pos, const Color us, const AttackMap& ours, const AttackMap& theirs,
                            Visitor& visitor) {
        const int king = lsb(pos.pieces[(int)opposite(us)][(int)PieceType::KING]);
        visitor.add(WEAK_KING_SQUARES, popcount(KING_ATTACKS[king] & ours.all & ~theirs.without_king()));

        const Bitboard safe = ~(pos.occupancy[(int)us] | theirs.all);
        const Bitboard diagonal = bishop_attacks((Square)king, pos.occupancy_all) & safe;
        const Bitboard straight = rook_attacks((Square)king, pos.occupancy_all) & safe;
        const auto add_checks = [&](const PieceType type, Bitboard squares) {
            for (; squares; squares &= squares - 1) visitor.add(SAFE_CHECK, (int)type);
        };
        add_checks(PieceType::KNIGHT, KNIGHT_ATTACKS[king] & safe & ours.knights);
        add_checks(PieceType::BISHOP, diagonal & ours.bishops);
        add_checks(PieceType::ROOK, straight & ours.rooks);
        add_checks(PieceType::QUEEN, (diagonal | straight) & ours.queens);
    }

    /// All terms but those of the pawn structure, which leaves the passed pawns
    template <typename Visitor>
    void visit_other_terms(const Position& pos, const Bitboard passed_white, const Bitboard passed_black,
                           Visitor& white, Visitor& black) {
        const AttackMap by_white = visit_pieces(pos, Color::WHITE, passed_white, white);
        const AttackMap by_black = visit_pieces(pos, Color::BLACK, passed_black, black);
        visit_threats(pos, Color::WHITE, by_white, by_black, white);
        visit_threats(pos, Color::BLACK, by_black, by_white, black);
        visit_king_dangers(pos, Color::WHITE, by_white, by_black, white);
        visit_king_dangers(pos, Color::BLACK, by_black, by_white, black);
    }

    /// Go through everything that counts. The visitors, one for each side, get
    /// add(table, index) for a term from EvalWeights.hpp and add_square(type, square,
    /// color) for a piece's place. The evaluation adds them up; the tuner in tools/
    /// records them.
    template <typename Visitor>
    void visit_terms(const Position& pos, Visitor& white, Visitor& black) {
        const Bitboard passed_white = visit_pawn_structure(pos, Color::WHITE, white);
        const Bitboard passed_black = visit_pawn_structure(pos, Color::BLACK, black);
        visit_other_terms(pos, passed_white, passed_black, white, black);
    }

}  // namespace chess::internal
