#include "internal/Position.hpp"

#include <algorithm>
#include <array>

#include "internal/PieceValues.hpp"
#include "internal/ZobristHasher.hpp"

namespace chess::internal {

    namespace {

        /// Put a piece on an empty square or take away the one that is there
        void toggle_piece(Position& pos, const Color color, const PieceType type, const Square sq) {
            const Piece piece = make_piece(color, type);
            toggle_bit(pos.pieces[(int)color][(int)type], sq);
            toggle_bit(pos.occupancy[(int)color], sq);
            toggle_bit(pos.occupancy_all, sq);
            const Term value = PIECE_VALUES_ON[(int)piece][(int)sq];
            if (get_bit(pos.occupancy_all, sq)) {
                pos.board[(int)sq] = (uint8_t)piece;
                pos.piece_values += value;
            } else {
                pos.board[(int)sq] = (uint8_t)Piece::NONE;
                pos.piece_values = pos.piece_values - value;
            }
            pos.zobrist_hash ^= zobrist().piece(piece, sq);
        }

        /// Move a piece to an empty square
        void move_piece(Position& pos, const Color color, const PieceType type, const Square from, const Square to) {
            const Piece piece = make_piece(color, type);
            const Bitboard both = 1ULL << (int)from | 1ULL << (int)to;
            pos.pieces[(int)color][(int)type] ^= both;
            pos.occupancy[(int)color] ^= both;
            pos.occupancy_all ^= both;
            pos.board[(int)from] = (uint8_t)Piece::NONE;
            pos.board[(int)to] = (uint8_t)piece;
            const auto& values = PIECE_VALUES_ON[(int)piece];
            pos.piece_values += values[(int)to] - values[(int)from];
            pos.zobrist_hash ^= zobrist().piece(piece, from) ^ zobrist().piece(piece, to);
        }

        /// Castling rights that survive a move from or to a square
        constexpr std::array<uint8_t, 64> KEPT_RIGHTS = [] {
            std::array<uint8_t, 64> kept{};
            kept.fill(0b1111);
            kept[(int)Square::E1] = BLACK_KINGSIDE | BLACK_QUEENSIDE;
            kept[(int)Square::H1] = 0b1111 & ~WHITE_KINGSIDE;
            kept[(int)Square::A1] = 0b1111 & ~WHITE_QUEENSIDE;
            kept[(int)Square::E8] = WHITE_KINGSIDE | WHITE_QUEENSIDE;
            kept[(int)Square::H8] = 0b1111 & ~BLACK_KINGSIDE;
            kept[(int)Square::A8] = 0b1111 & ~BLACK_QUEENSIDE;
            return kept;
        }();

        /// The square of a pawn that was, or would be, captured en passant
        Square en_passant_victim(const Square target, const Color capturer) {
            return Square((int)target + (capturer == Color::WHITE ? -8 : 8));
        }

        void add_moves(const Position& pos, const Square from, Bitboard targets, MoveList& moves) {
            targets &= ~pos.occupancy[(int)pos.side_to_move];
            while (targets) {
                const auto to = (Square)pop_lsb(targets);
                moves.add(Move(from, to, get_bit(pos.occupancy_all, to) ? MoveFlag::CAPTURE : MoveFlag::NORMAL));
            }
        }

        void add_pawn_move(const Square from, const Square to, const bool capture, MoveList& moves) {
            if (const int rank = square_rank(to); rank == 0 || rank == 7) {
                const MoveFlag flag = capture ? MoveFlag::CAPTURE_PROMOTION : MoveFlag::PROMOTION;
                for (const PieceType type : {PieceType::QUEEN, PieceType::ROOK, PieceType::BISHOP, PieceType::KNIGHT})
                    moves.add(Move(from, to, flag, type));
            } else {
                moves.add(Move(from, to, capture ? MoveFlag::CAPTURE : MoveFlag::NORMAL));
            }
        }

        void generate_pawn_moves(const Position& pos, const bool tactical_only, MoveList& moves) {
            const Color us = pos.side_to_move;
            const int direction = us == Color::WHITE ? 8 : -8;
            const int start_rank = us == Color::WHITE ? 1 : 6;
            const int promoting_rank = us == Color::WHITE ? 6 : 1;

            Bitboard pawns = pos.pieces[(int)us][(int)PieceType::PAWN];
            while (pawns) {
                const int sq = pop_lsb(pawns);
                const auto from = (Square)sq;

                // Pawns never stand on the last rank, so there is always a square ahead
                if (const auto to = (Square)(sq + direction);
                    !get_bit(pos.occupancy_all, to) && (!tactical_only || square_rank(from) == promoting_rank)) {
                    add_pawn_move(from, to, false, moves);
                    if (const auto double_to = (Square)(sq + 2 * direction);
                        square_rank(from) == start_rank && !get_bit(pos.occupancy_all, double_to))
                        moves.add(Move(from, double_to));
                }

                const Bitboard attacks = PAWN_ATTACKS[(int)us][sq];
                Bitboard captures = attacks & pos.occupancy[(int)opposite(us)];
                while (captures) add_pawn_move(from, (Square)pop_lsb(captures), true, moves);

                if (pos.en_passant_square != Square::INVALID && get_bit(attacks, pos.en_passant_square))
                    moves.add(Move(from, pos.en_passant_square, MoveFlag::EN_PASSANT));
            }
        }

        void generate_castling_moves(const Position& pos, MoveList& moves) {
            const Color us = pos.side_to_move;
            const Color them = opposite(us);
            const int king = (int)(us == Color::WHITE ? Square::E1 : Square::E8);
            const auto safe = [&](const int sq) { return !attackers(pos, (Square)sq, them); };

            // Having the right means that the king and rook are still in place
            if (pos.castle_rights & (us == Color::WHITE ? WHITE_KINGSIDE : BLACK_KINGSIDE)) {
                const Bitboard between = 0b11ULL << (king + 1);
                if (!(pos.occupancy_all & between) && safe(king) && safe(king + 1) && safe(king + 2))
                    moves.add(Move((Square)king, (Square)(king + 2), MoveFlag::CASTLING));
            }
            if (pos.castle_rights & (us == Color::WHITE ? WHITE_QUEENSIDE : BLACK_QUEENSIDE)) {
                const Bitboard between = 0b111ULL << (king - 3);
                if (!(pos.occupancy_all & between) && safe(king) && safe(king - 1) && safe(king - 2))
                    moves.add(Move((Square)king, (Square)(king - 2), MoveFlag::CASTLING));
            }
        }

    }  // namespace

    Position starting_position() {
        init_attacks();
        Position pos;
        constexpr PieceType back_rank[] = {
            PieceType::ROOK, PieceType::KNIGHT, PieceType::BISHOP, PieceType::QUEEN,
            PieceType::KING, PieceType::BISHOP, PieceType::KNIGHT, PieceType::ROOK};
        for (int file = 0; file < 8; ++file) {
            put_piece(pos, make_piece(Color::WHITE, back_rank[file]), make_square(file, 0));
            put_piece(pos, Piece::WHITE_PAWN, make_square(file, 1));
            put_piece(pos, Piece::BLACK_PAWN, make_square(file, 6));
            put_piece(pos, make_piece(Color::BLACK, back_rank[file]), make_square(file, 7));
        }
        pos.castle_rights = 0b1111;
        pos.zobrist_hash ^= state_hash(pos);
        return pos;
    }

    void put_piece(Position& pos, const Piece piece, const Square sq) {
        toggle_piece(pos, get_piece_color(piece), get_piece_type(piece), sq);
    }

    /// Only counts the en passant square if a pawn stands ready to use it. Otherwise the
    /// position is the same as one reached without a double push.
    static Hash en_passant_hash(const Position& pos) {
        const Square ep = pos.en_passant_square;
        if (ep == Square::INVALID) return 0;
        const Color us = pos.side_to_move;
        const bool usable = PAWN_ATTACKS[(int)opposite(us)][(int)ep] & pos.pieces[(int)us][(int)PieceType::PAWN];
        return usable ? zobrist().en_passant(ep) : 0;
    }

    Hash state_hash(const Position& pos) {
        const Hash side = pos.side_to_move == Color::BLACK ? zobrist().black_to_move() : 0;
        return side ^ zobrist().castling(pos.castle_rights) ^ en_passant_hash(pos);
    }

    Bitboard attackers(const Position& pos, const Square sq, const Color by) {
        return attackers(pos, sq, by, pos.occupancy_all);
    }

    Bitboard attackers(const Position& pos, const Square sq, const Color by, const Bitboard occupancy) {
        const auto& pieces = pos.pieces[(int)by];
        const Bitboard queens = pieces[(int)PieceType::QUEEN];
        // Look from the square outwards. A pawn attacks it from where an opposing pawn
        // on the square would attack.
        return (PAWN_ATTACKS[(int)opposite(by)][(int)sq] & pieces[(int)PieceType::PAWN])
             | (KNIGHT_ATTACKS[(int)sq] & pieces[(int)PieceType::KNIGHT])
             | (KING_ATTACKS[(int)sq] & pieces[(int)PieceType::KING])
             | (bishop_attacks(sq, occupancy) & (pieces[(int)PieceType::BISHOP] | queens))
             | (rook_attacks(sq, occupancy) & (pieces[(int)PieceType::ROOK] | queens));
    }

    bool is_in_check(const Position& pos, const Color color) {
        const auto king = (Square)lsb(pos.pieces[(int)color][(int)PieceType::KING]);
        return attackers(pos, king, opposite(color)) != 0;
    }

    /// Pieces of either side that stand alone between a king and a slider of one side
    static Bitboard lone_blockers(const Position& pos, const Square king, const Color sliders) {
        const auto& pieces = pos.pieces[(int)sliders];
        const Bitboard queens = pieces[(int)PieceType::QUEEN];
        Bitboard blockers = 0;
        const auto add = [&](Bitboard bb, const auto& attacks) {
            while (bb) {
                const auto slider = (Square)pop_lsb(bb);
                const Bitboard between = attacks(king, 1ULL << (int)slider) & attacks(slider, 1ULL << (int)king) &
                                         pos.occupancy_all;
                if (between && !(between & (between - 1))) blockers |= between;
            }
        };
        // Those that would attack the king on an empty board
        add(rook_attacks(king, 0) & (pieces[(int)PieceType::ROOK] | queens), rook_attacks);
        add(bishop_attacks(king, 0) & (pieces[(int)PieceType::BISHOP] | queens), bishop_attacks);
        return blockers;
    }

    static Square king_of(const Position& pos, const Color color) {
        return (Square)lsb(pos.pieces[(int)color][(int)PieceType::KING]);
    }

    Bitboard pinned_pieces(const Position& pos, const Color color) {
        return lone_blockers(pos, king_of(pos, color), opposite(color)) & pos.occupancy[(int)color];
    }

    CheckSquares::CheckSquares(const Position& pos) {
        const Color us = pos.side_to_move, them = opposite(us);
        const Square king = king_of(pos, them);
        const Bitboard diagonal = bishop_attacks(king, pos.occupancy_all);
        const Bitboard straight = rook_attacks(king, pos.occupancy_all);
        squares = {PAWN_ATTACKS[(int)them][(int)king], KNIGHT_ATTACKS[(int)king], diagonal, straight,
                   diagonal | straight, 0};  // a king never gives check
        uncovering = lone_blockers(pos, king, us) & pos.occupancy[(int)us];
    }

    void apply_move(Position& pos, const Move move) {
        const Square from = move.from();
        const Square to = move.to();
        const Color us = pos.side_to_move;
        const Color them = opposite(us);
        const PieceType type = get_piece_type(piece_at(pos, from));

        pos.zobrist_hash ^= en_passant_hash(pos);

        if (move.is_capture()) {
            const Square victim = move.is_en_passant() ? en_passant_victim(to, us) : to;
            toggle_piece(pos, them, get_piece_type(piece_at(pos, victim)), victim);
        }
        if (move.is_promotion()) {
            toggle_piece(pos, us, type, from);
            toggle_piece(pos, us, move.promotion(), to);
        } else {
            move_piece(pos, us, type, from, to);
        }

        if (move.is_castling()) {
            const bool kingside = square_file(to) == 6;
            const int rank = square_rank(to);
            const Square rook_from = make_square(kingside ? 7 : 0, rank), rook_to = make_square(kingside ? 5 : 3, rank);
            move_piece(pos, us, PieceType::ROOK, rook_from, rook_to);
        }

        const uint8_t kept_rights = pos.castle_rights & KEPT_RIGHTS[(int)from] & KEPT_RIGHTS[(int)to];
        if (kept_rights != pos.castle_rights) {
            pos.zobrist_hash ^= zobrist().castling(pos.castle_rights) ^ zobrist().castling(kept_rights);
            pos.castle_rights = kept_rights;
        }
        const bool double_push = type == PieceType::PAWN && std::abs((int)to - (int)from) == 16;
        pos.en_passant_square = double_push ? en_passant_victim(to, us) : Square::INVALID;
        pos.halfmove_clock = type == PieceType::PAWN || move.is_capture() ? 0 : pos.halfmove_clock + 1;
        if (us == Color::BLACK) ++pos.fullmove_number;
        pos.side_to_move = them;

        pos.zobrist_hash ^= zobrist().black_to_move() ^ en_passant_hash(pos);
    }

    void apply_null_move(Position& pos) {
        pos.zobrist_hash ^= zobrist().black_to_move() ^ en_passant_hash(pos);
        pos.en_passant_square = Square::INVALID;
        pos.halfmove_clock = 0;  // positions before the pass cannot be repeated after it
        pos.side_to_move = opposite(pos.side_to_move);
    }

    static void generate(const Position& pos, const bool tactical_only, MoveList& moves) {
        moves.clear();
        generate_pawn_moves(pos, tactical_only, moves);

        const auto& pieces = pos.pieces[(int)pos.side_to_move];
        const Bitboard targets = tactical_only ? pos.occupancy[(int)opposite(pos.side_to_move)] : ~0ULL;
        const auto generate = [&](const PieceType type, const auto& attacks) {
            Bitboard bb = pieces[(int)type];
            while (bb) {
                const auto from = (Square)pop_lsb(bb);
                add_moves(pos, from, attacks(from) & targets, moves);
            }
        };
        generate(PieceType::KNIGHT, [](const Square sq) { return KNIGHT_ATTACKS[(int)sq]; });
        generate(PieceType::BISHOP, [&](const Square sq) { return bishop_attacks(sq, pos.occupancy_all); });
        generate(PieceType::ROOK, [&](const Square sq) { return rook_attacks(sq, pos.occupancy_all); });
        generate(PieceType::QUEEN, [&](const Square sq) { return queen_attacks(sq, pos.occupancy_all); });
        generate(PieceType::KING, [](const Square sq) { return KING_ATTACKS[(int)sq]; });
        if (!tactical_only) generate_castling_moves(pos, moves);
    }

    void generate_pseudo_legal_moves(const Position& pos, MoveList& moves) {
        generate(pos, false, moves);
    }

    void generate_pseudo_legal_tactical_moves(const Position& pos, MoveList& moves) {
        generate(pos, true, moves);
    }

    /// Squares between two on one line, or none
    static Bitboard between(const Square a, const Square b) {
        const Bitboard at_a = 1ULL << (int)a, at_b = 1ULL << (int)b;
        if (rook_attacks(a, 0) & at_b) return rook_attacks(a, at_b) & rook_attacks(b, at_a);
        if (bishop_attacks(a, 0) & at_b) return bishop_attacks(a, at_b) & bishop_attacks(b, at_a);
        return 0;
    }

    void generate_evasions(const Position& pos, MoveList& moves) {
        const Color us = pos.side_to_move, them = opposite(us);
        const Square king = king_of(pos, us);
        const Bitboard checkers = attackers(pos, king, them);
        const Bitboard pinned = pinned_pieces(pos, us);
        // The king must not step back along the line of the check, so he does not block it
        const Bitboard without_king = clear_bit(pos.occupancy_all, king);
        // Take the only checker or step in between. Against two, only the king can move.
        const Bitboard useful = checkers & (checkers - 1) ? 0 : checkers | between(king, (Square)lsb(checkers));

        MoveList pseudo_legal;
        generate_pseudo_legal_moves(pos, pseudo_legal);
        for (const Move move : pseudo_legal) {
            const bool legal = move.from() == king      ? !attackers(pos, move.to(), them, without_king)
                               : move.is_en_passant()   ? keeps_king_safe(pos, move)
                                                        : get_bit(useful, move.to()) && !get_bit(pinned, move.from());
            if (legal) moves.add(move);
        }
    }

    bool has_legal_move(const Position& pos) {
        MoveList moves;
        generate_pseudo_legal_moves(pos, moves);
        return std::ranges::any_of(moves, [&](const Move move) { return keeps_king_safe(pos, move); });
    }

    bool keeps_king_safe(const Position& pos, const Move move) {
        Position next = pos;
        apply_move(next, move);
        return !is_in_check(next, pos.side_to_move);
    }

    bool is_insufficient_material(const Position& pos) {
        const auto both = [&](const PieceType type) { return pos.pieces[0][(int)type] | pos.pieces[1][(int)type]; };
        if (both(PieceType::PAWN) | both(PieceType::ROOK) | both(PieceType::QUEEN)) return false;

        const Bitboard bishops = both(PieceType::BISHOP);
        const Bitboard knights = both(PieceType::KNIGHT);
        if (popcount(bishops | knights) <= 1) return true;

        constexpr Bitboard DARK_SQUARES = 0xAA55AA55AA55AA55ULL;
        return !knights && (!(bishops & DARK_SQUARES) || !(bishops & ~DARK_SQUARES));
    }

    void generate_legal_moves(const Position& pos, MoveList& moves) {
        MoveList pseudo_legal;
        generate_pseudo_legal_moves(pos, pseudo_legal);

        moves.clear();
        for (const Move move : pseudo_legal)
            if (keeps_king_safe(pos, move)) moves.add(move);
    }

}  // namespace chess::internal
