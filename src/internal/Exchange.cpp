#include "internal/Exchange.hpp"

#include <algorithm>
#include <array>

namespace chess::internal {

    namespace {

        // The king can take last, but nothing may take it
        constexpr std::array<Score, 7> VALUES = {
            PIECE_VALUES[0], PIECE_VALUES[1], PIECE_VALUES[2], PIECE_VALUES[3], PIECE_VALUES[4], 20'000, 0};

        constexpr Score value(const PieceType type) { return VALUES[(int)type]; }

    }  // namespace

    Score exchange_score(const Position& pos, const Move move) {
        const Square target = move.to();
        const auto both = [&](const PieceType type) { return pos.pieces[0][(int)type] | pos.pieces[1][(int)type]; };
        const Bitboard diagonal = both(PieceType::BISHOP) | both(PieceType::QUEEN);
        const Bitboard straight = both(PieceType::ROOK) | both(PieceType::QUEEN);

        // gains[n] is what the n-th capture wins if nothing follows
        std::array<Score, 33> gains;  // filled as far as needed
        PieceType standing = get_piece_type(piece_at(pos, move.from()));  // on the target, up for capture
        gains[0] = move.is_en_passant() ? value(PieceType::PAWN) : value(get_piece_type(piece_at(pos, target)));
        if (move.is_promotion()) {
            gains[0] += value(move.promotion()) - value(PieceType::PAWN);
            standing = move.promotion();
        }

        Bitboard occupied = clear_bit(pos.occupancy_all, move.from());
        if (move.is_en_passant()) occupied = clear_bit(occupied, make_square(square_file(target), square_rank(move.from())));

        // Bishops, rooks and queens are added below
        Bitboard all = (PAWN_ATTACKS[(int)Color::BLACK][(int)target] & pos.pieces[(int)Color::WHITE][(int)PieceType::PAWN])
                     | (PAWN_ATTACKS[(int)Color::WHITE][(int)target] & pos.pieces[(int)Color::BLACK][(int)PieceType::PAWN])
                     | (KNIGHT_ATTACKS[(int)target] & both(PieceType::KNIGHT))
                     | (KING_ATTACKS[(int)target] & both(PieceType::KING));
        Color side = opposite(pos.side_to_move);
        int count = 0;
        while (true) {
            // Pieces that were hidden behind one that has left can join in
            all |= bishop_attacks(target, occupied) & diagonal;
            all |= rook_attacks(target, occupied) & straight;
            all &= occupied;

            const Bitboard ours = all & pos.occupancy[(int)side];
            if (!ours) break;
            int type = 0;
            while (!(ours & pos.pieces[(int)side][type])) ++type;
            if ((PieceType)type == PieceType::KING && (all & pos.occupancy[(int)opposite(side)])) break;

            ++count;
            gains[count] = value(standing) - gains[count - 1];
            standing = (PieceType)type;
            occupied = clear_bit(occupied, (Square)lsb(ours & pos.pieces[(int)side][type]));
            side = opposite(side);
        }

        // Backwards: nobody has to continue if stopping is better
        for (; count > 0; --count) gains[count - 1] = -std::max(-gains[count - 1], gains[count]);
        return gains[0];
    }

}  // namespace chess::internal
