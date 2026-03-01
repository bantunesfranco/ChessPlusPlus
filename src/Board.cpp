#include <format>
#include <sstream>

#include "chess/types.hpp"
#include "chess/Board.hpp"

#include <algorithm>
#include <iostream>
#include <ranges>
#include <unordered_map>

#include "chess/Move.hpp"
#include "chess/ZobristHasher.hpp"
#include "chess/internal/Bitboard.hpp"

using namespace chess;

namespace chess
{
    constexpr uint8_t WHITE_KINGSIDE  = 0b0001;
    constexpr uint8_t WHITE_QUEENSIDE = 0b0010;
    constexpr uint8_t BLACK_KINGSIDE  = 0b0100;
    constexpr uint8_t BLACK_QUEENSIDE = 0b1000;
    constexpr uint8_t ALL_CASTLE_RIGHTS = WHITE_KINGSIDE | WHITE_QUEENSIDE | BLACK_KINGSIDE | BLACK_QUEENSIDE;
    constexpr uint8_t WHITE_CASTLE_MASK = WHITE_KINGSIDE | WHITE_QUEENSIDE;
    constexpr uint8_t BLACK_CASTLE_MASK = BLACK_KINGSIDE | BLACK_QUEENSIDE;

    // ============================================================================
    // Board::Impl (internal)
    // ============================================================================

    class Board::Impl
    {
    public:
        Impl();
        Impl(const Impl& other) = default;
        Impl& operator=(const Impl& other) = default;

        Position position;
        ZobristHasher hasher;
        std::vector<MoveUndo> undo_history;

        static constexpr std::string_view DEFAULT_BOARD = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR";

        void reset();
        void parse_fen(const std::string& fen);
        [[nodiscard]] std::string position_to_fen() const;
        [[nodiscard]] std::string board_to_ascii() const;
        [[nodiscard]] std::optional<Piece> get_piece_at(Square sq) const;
        [[nodiscard]] std::vector<Square> pieces_of_color(Color color) const;
        [[nodiscard]] std::vector<Square> pieces_of_type(Color color, PieceType type) const;
        [[nodiscard]] bool is_legal_move(Move move);
        [[nodiscard]] bool is_in_check(Color color) const;
        [[nodiscard]] bool is_stalemate();
        [[nodiscard]] bool is_checkmate();
        std::string move_to_san(const Move& move);
        [[nodiscard]] std::vector<Move> get_move_history() const;

        void generate_all_moves(MoveList& moves, bool clear);
        void generate_pseudo_legal_moves(MoveList& moves) const;
        void generate_pawn_moves(Color color, MoveList& moves) const;
        void generate_knight_moves(Color color, MoveList& moves) const;
        void generate_king_moves(Color color, MoveList& moves) const;
        void generate_bishop_moves(Square sq, MoveList& moves) const;
        void generate_rook_moves(Square sq, MoveList& moves) const;
        void generate_queen_moves(Square sq, MoveList& moves) const;
        void generate_checks(MoveList& moves, bool clear);
        void generate_castling_moves(Color color, MoveList& moves) const;

        [[nodiscard]] bool is_square_attacked_by(Square sq, Color enemy_color) const;
        [[nodiscard]] bool is_king_under_attack(Color king_color) const;

        [[nodiscard]] uint8_t calculate_new_castle_rights(Move move) const;
        [[nodiscard]] std::optional<Square> calculate_new_en_passant(Move move);
        void remove_piece(Color color, PieceType type, Square sq);
        void place_piece(Color color, PieceType type, Square sq);
        void move_piece(Color color, PieceType type, Square from, Square to);
        void make_move(const Move& move);
        void undo_move();
        void make_null_move();
        void undo_null_move();
        std::pair<Square, Square> castling_rook_squares(Square king_to);

        [[nodiscard]] Square find_king(Color color) const;
        void update_occupancy();

    private:
        void parse_board(const std::string_view& board_str, Bitboard pieces[2][6]);
        [[nodiscard]] std::string board_to_fen() const;
        [[nodiscard]] std::string castle_rights_to_string(uint8_t castle_rights) const;
    };

    Board::Impl::Impl() { reset(); }

    std::vector<Move> Board::Impl::get_move_history() const {
        std::vector<Move> moves;
        for (const auto& undo : undo_history)
            moves.push_back(undo.move);
        return moves;
    }

    void Board::Impl::generate_pseudo_legal_moves(MoveList& moves) const {
        moves.clear();

        const Color player = position.side_to_move;

        generate_pawn_moves(player, moves);
        generate_knight_moves(player, moves);
        generate_king_moves(player, moves);

        for (const Square sq : pieces_of_type(player, BISHOP))
            generate_bishop_moves(sq, moves);

        for (const Square sq : pieces_of_type(player, ROOK))
            generate_rook_moves(sq, moves);

        for (const Square sq : pieces_of_type(player, QUEEN))
            generate_queen_moves(sq, moves);
    }

    void Board::Impl::generate_pawn_moves(const Color color, MoveList& moves) const {
        Bitboard pawns = position.pieces[color][PAWN];

        while (pawns) {
            const auto from     = (Square)internal::lsb(pawns);
            const int direction = (color == WHITE) ? 8 : -8;

            // --- Single and double push ---
            const int sq = (int)from + direction;
            if (auto to = SQUARES[sq]; sq >= A1 && sq <= H8 && !get_piece_at(to)) {
                const auto rank_to = square_rank(to);
                const auto rank_from = square_rank(from);

                // Pawn single push
                if ((color == WHITE && rank_to == RANK_8) || (color == BLACK && rank_to == RANK_1)) {
                    moves.add(Move(from, to, MoveFlag::PROMOTION, QUEEN));
                    moves.add(Move(from, to, MoveFlag::PROMOTION, ROOK));
                    moves.add(Move(from, to, MoveFlag::PROMOTION, BISHOP));
                    moves.add(Move(from, to, MoveFlag::PROMOTION, KNIGHT));
                } else {
                    moves.add(Move(from, to, MoveFlag::NORMAL));
                    // Double push from starting rank
                    if ((color == WHITE && rank_from == RANK_2) || (color == BLACK && rank_from == RANK_7)) {
                        if (to = SQUARES[from + 2 * direction]; !get_piece_at(to))
                            moves.add(Move(from, to, MoveFlag::NORMAL));
                    }
                }

            }

            // Pawn captures
            Bitboard attacks = internal::PAWN_ATTACKS[color][from] & position.occupancy[color ^ 1];
            while (attacks) {
                const auto to      = (Square)internal::lsb(attacks);
                const auto target  = get_piece_at(to);
                const auto rank_to = square_rank(to);

                if (!target.has_value() || target->type == KING) {
                    attacks &= attacks - 1;
                    continue;  // Can't capture the king or own pieces
                }

                assert(target.has_value() && "There should be a piece on the target square for a capture move");

                // Check for promotion - normal or capture
                if ((color == WHITE && rank_to == RANK_8) || (color == BLACK && rank_to == RANK_1))
                {
                    moves.add(Move(from, to, MoveFlag::CAPTURE_PROMOTION, QUEEN));
                    moves.add(Move(from, to, MoveFlag::CAPTURE_PROMOTION, ROOK));
                    moves.add(Move(from, to, MoveFlag::CAPTURE_PROMOTION, BISHOP));
                    moves.add(Move(from, to, MoveFlag::CAPTURE_PROMOTION, KNIGHT));
                }
                else {
                    moves.add(Move(from, to, MoveFlag::CAPTURE));
                }

                attacks &= attacks - 1;
            }

            if (position.en_passant_square) {
                const Square ep_sq = position.en_passant_square.value();
                if (internal::PAWN_ATTACKS[color][from] & (1ULL << ep_sq))
                    moves.add(Move(from, ep_sq, MoveFlag::EN_PASSANT));
            }

            pawns &= pawns - 1;
        }
    }

    // void Board::Impl::generate_knight_moves(const Color color, MoveList& moves) const {
    //     Bitboard knights = position.pieces[color][KNIGHT];
    //     while (knights) {
    //         const auto from = (Square)internal::lsb(knights);
    //
    //         Bitboard attacks = internal::KNIGHT_ATTACKS[from] & ~position.occupancy[color];
    //         while (attacks) {
    //             const auto to = (Square)internal::lsb(attacks);
    //
    //             if (const auto target = get_piece_at(to); !target) {
    //                 moves.add(Move(from, to, MoveFlag::NORMAL));
    //             } else if (target->type != KING) {
    //                 moves.add(Move(from, to, MoveFlag::CAPTURE));
    //             }
    //
    //             attacks &= attacks - 1;
    //         }
    //
    //         knights &= knights - 1;
    //     }
    // }


    void Board::Impl::generate_knight_moves(const Color color, MoveList& moves) const
    {
        Bitboard knights = position.pieces[color][KNIGHT];
        const Bitboard enemy = position.occupancy[color ^ 1];

        while (knights)
        {
            const auto from = (Square)internal::lsb(knights);

            const Bitboard attacks = internal::KNIGHT_ATTACKS[from];

            // Quiet moves
            Bitboard quiet = attacks & ~position.occupancy_all;
            while (quiet)
            {
                const auto to = (Square)internal::lsb(quiet);
                moves.add(Move(from, to, MoveFlag::NORMAL));

                quiet &= quiet - 1;
            }

            // Captures (never king — generation rule)
            Bitboard captures = attacks & enemy;
            while (captures)
            {
                const auto to = (Square)internal::lsb(captures);
                const auto target = get_piece_at(to);

                assert(target.has_value() && "There should be a piece on the target square for a capture move");

                if (target->type != KING)   // never generate king captures
                    moves.add(Move(from, to, MoveFlag::CAPTURE));

                captures &= captures - 1;
            }

            knights &= knights - 1;
        }
    }

    // void Board::Impl::generate_king_moves(const Color color, MoveList& moves) const {
    //     const Bitboard kings = position.pieces[color][KING];
    //     assert(kings != 0 && "There should always be a king on the board for each color");
    //
    //     const auto from = (Square)internal::lsb(kings);
    //
    //     Bitboard attacks = internal::KING_ATTACKS[from] & ~position.occupancy[color];
    //     while (attacks) {
    //         const auto to = (Square)internal::lsb(attacks);
    //
    //         if (const auto target = get_piece_at(to); !target) {
    //             moves.add(Move(from, to, MoveFlag::NORMAL));
    //         } else if (target->type != KING) {
    //             moves.add(Move(from, to, MoveFlag::CAPTURE));
    //         }
    //
    //         attacks &= attacks - 1;
    //     }
    //
    //     generate_castling_moves(position.side_to_move, moves);
    // }

    void Board::Impl::generate_king_moves(const Color color, MoveList& moves) const
    {
        const Bitboard king_bb = position.pieces[color][KING];
        assert(king_bb && "King must exist");

        const auto from = (Square)internal::lsb(king_bb);

        const Bitboard enemy = position.occupancy[color ^ 1];
        const Bitboard attacks = internal::KING_ATTACKS[from];

        // Quiet moves
        Bitboard quiet = attacks & ~position.occupancy_all;
        while (quiet)
        {
            const auto to = (Square)internal::lsb(quiet);
            moves.add(Move(from, to, MoveFlag::NORMAL));

            quiet &= quiet - 1;
        }

        // Captures (never capture king)
        Bitboard captures = attacks & enemy;
        while (captures)
        {
            const auto to = (Square)internal::lsb(captures);
            const auto target = get_piece_at(to);

            assert(target.has_value() && "There should be a piece on the target square for a capture move");

            if (target->type != KING)
                moves.add(Move(from, to, MoveFlag::CAPTURE));

            captures &= captures - 1;
        }

        generate_castling_moves(color, moves);
    }

    void Board::Impl::generate_castling_moves(const Color color, MoveList& moves) const {
        // White castling
        if (color == WHITE) {
            // Kingside castling (e1 to g1)
            if (position.castle_rights & WHITE_KINGSIDE) {  // White kingside right exists
                // Check if f1 and g1 are empty
                if (!get_piece_at(F1) && !get_piece_at(G1)) {
                    // Check if e1, f1, g1 are not under attack
                    if (!is_square_attacked_by(E1, BLACK) &&
                        !is_square_attacked_by(F1, BLACK) &&
                        !is_square_attacked_by(G1, BLACK)) {
                        moves.add(Move(E1, G1, MoveFlag::CASTLING));
                    }
                }
            }

            // Queenside castling (e1 to c1)
            if (position.castle_rights & WHITE_QUEENSIDE) {  // White queenside right exists
                // Check if b1, c1, d1 are empty
                if (!get_piece_at(B1) && !get_piece_at(C1) && !get_piece_at(D1)) {
                    // Check if e1, d1, c1 are not under attack
                    if (!is_square_attacked_by(E1, BLACK) &&
                        !is_square_attacked_by(D1, BLACK) &&
                        !is_square_attacked_by(C1, BLACK)) {
                        moves.add(Move(E1, C1, MoveFlag::CASTLING));
                    }
                }
            }
        }

        // Black castling
        if (color == BLACK) {
            // Kingside castling (e8 to g8)
            if (position.castle_rights & BLACK_KINGSIDE) {  // Black kingside right exists
                // Check if f8 and g8 are empty
                if (!get_piece_at(F8) && !get_piece_at(G8)) {
                    // Check if e8, f8, g8 are not under attack
                    if (!is_square_attacked_by(E8, WHITE) &&
                        !is_square_attacked_by(F8, WHITE) &&
                        !is_square_attacked_by(G8, WHITE)) {
                        moves.add(Move(E8, G8, MoveFlag::CASTLING));
                    }
                }
            }

            // Queenside castling (e8 to c8)
            if (position.castle_rights & BLACK_QUEENSIDE) {  // Black queenside right exists
                // Check if b8, c8, d8 are empty
                if (!get_piece_at(B8) && !get_piece_at(C8) && !get_piece_at(D8)) {
                    // Check if e8, d8, c8 are not under attack
                    if (!is_square_attacked_by(E8, WHITE) &&
                        !is_square_attacked_by(D8, WHITE) &&
                        !is_square_attacked_by(C8, WHITE)) {
                        moves.add(Move(E8, C8, MoveFlag::CASTLING));
                    }
                }
            }
        }
    }

    // void Board::Impl::generate_bishop_moves(const Square sq, MoveList& moves) const {
    //     Bitboard attacks = internal::bishop_attacks(sq, position.occupancy_all) & ~position.occupancy[position.side_to_move];
    //     while (attacks) {
    //         const auto to = (Square)internal::lsb(attacks);
    //
    //         if (const auto target = get_piece_at(to); !target) {
    //             moves.add(Move(sq, to, MoveFlag::NORMAL));
    //         } else if (target->type != KING && target->color != position.side_to_move) {
    //             moves.add(Move(sq, to, MoveFlag::CAPTURE));
    //         }
    //
    //         attacks &= attacks - 1;
    //     }
    // }

    void Board::Impl::generate_bishop_moves(Square sq, MoveList& moves) const
    {
        const Color color = position.side_to_move;
        const Bitboard enemy = position.occupancy[color ^ 1];
        const Bitboard attacks = internal::bishop_attacks(sq, position.occupancy_all);

        // Quiet
        Bitboard quiet = attacks & ~position.occupancy_all;
        while (quiet)
        {
            const auto to = (Square)internal::lsb(quiet);
            moves.add(Move(sq, to, MoveFlag::NORMAL));

            quiet &= quiet - 1;
        }

        // Captures
        Bitboard captures = attacks & enemy;
        while (captures)
        {
            const auto to = (Square)internal::lsb(captures);
            const auto target = get_piece_at(to);

            assert(target.has_value() && "There should be a piece on the target square for a capture move");

            if (target->type != KING)
                moves.add(Move(sq, to, MoveFlag::CAPTURE));

            captures &= captures - 1;
        }
    }

    // void Board::Impl::generate_rook_moves(const Square sq, MoveList& moves) const {
    //     Bitboard attacks = internal::rook_attacks(sq, position.occupancy_all) & ~position.occupancy[position.side_to_move];
    //     while (attacks) {
    //         const auto to = (Square)internal::lsb(attacks);
    //
    //         if (const auto target = get_piece_at(to); !target) {
    //             moves.add(Move(sq, to, MoveFlag::NORMAL));
    //         } else if (target->type != KING && target->color != position.side_to_move) {
    //             moves.add(Move(sq, to, MoveFlag::CAPTURE));
    //         }
    //
    //         attacks &= attacks - 1;
    //     }
    // }

    void Board::Impl::generate_rook_moves(const Square sq, MoveList& moves) const
    {
        const Color us = position.side_to_move;
        const Bitboard enemy = position.occupancy[us ^ 1];

        const Bitboard attacks = internal::rook_attacks(sq, position.occupancy_all);

        // Quiet moves
        Bitboard quiet = attacks & ~position.occupancy_all;
        while (quiet)
        {
            const auto to = (Square)internal::lsb(quiet);
            moves.add(Move(sq, to, MoveFlag::NORMAL));
            quiet &= quiet - 1;
        }

        // Captures
        Bitboard captures = attacks & enemy;
        while (captures)
        {
            const auto to = (Square)internal::lsb(captures);
            const auto target = get_piece_at(to);

            assert(target.has_value() && "There should be a piece on the target square for a capture move");

            if (target->type != KING)   // never generate king captures
                moves.add(Move(sq, to, MoveFlag::CAPTURE));

            captures &= captures - 1;
        }
    }

    // void Board::Impl::generate_queen_moves(const Square sq, MoveList& moves) const {
    //     Bitboard attacks = internal::queen_attacks(sq, position.occupancy_all) & ~position.occupancy[position.side_to_move];
    //     while (attacks) {
    //         const auto to = (Square)internal::lsb(attacks);
    //
    //         if (const auto target = get_piece_at(to); !target) {
    //             moves.add(Move(sq, to, MoveFlag::NORMAL));
    //         } else if (target->type != KING && target->color != position.side_to_move) {
    //             moves.add(Move(sq, to, MoveFlag::CAPTURE));
    //         }
    //
    //         attacks &= attacks - 1;
    //     }
    // }

    void Board::Impl::generate_queen_moves(Square sq, MoveList& moves) const
    {
        const Color us = position.side_to_move;
        const Bitboard enemy = position.occupancy[us ^ 1];
        const Bitboard attacks = internal::queen_attacks(sq, position.occupancy_all);

        // Quiet moves
        Bitboard quiet = attacks & ~position.occupancy_all;
        while (quiet)
        {
            const auto to = (Square)internal::lsb(quiet);
            moves.add(Move(sq, to, MoveFlag::NORMAL));

            quiet &= quiet - 1;
        }

        // Captures
        Bitboard captures = attacks & enemy;
        while (captures)
        {
            const auto to = (Square)internal::lsb(captures);
            const auto target = get_piece_at(to);

            assert(target.has_value() && "There should be a piece on the target square for a capture move");

            if (target->type != KING)
                moves.add(Move(sq, to, MoveFlag::CAPTURE));

            captures &= captures - 1;
        }
    }

    void Board::Impl::generate_checks(MoveList& moves, const bool clear)
    {
        MoveList pseudo_moves;
        generate_pseudo_legal_moves(pseudo_moves);

        if (clear) moves.clear();
        for (const Move& move : pseudo_moves) {;
            make_move(move);

            // After apply_move(), side_to_move has switched
            // Check if the opponent (now to move) is in check
            const bool is_check = is_in_check(position.side_to_move);

            // Also verify the move was legal (we didn't leave our own king in check)
            const bool is_legal = !is_in_check(COLORS[position.side_to_move ^ 1]);

            if (is_check && is_legal)
                moves.add(move);

            undo_move();
        }
    }

    bool Board::Impl::is_square_attacked_by(const Square sq, const Color enemy_color) const
    {
        using namespace internal;

        if (KNIGHT_ATTACKS[sq] & position.pieces[enemy_color][KNIGHT])
            return true;

        if (KING_ATTACKS[sq] & position.pieces[enemy_color][KING])
            return true;

        // Pawns
        const Bitboard pawns = position.pieces[enemy_color][PAWN];
        if (enemy_color == WHITE) {
            // White pawns attack diagonally upward (sq - 7, sq - 9)
            if (pawns & pawn_attacks_to_square_black(sq)) return true;
        } else {
            // Black pawns attack diagonally downward (sq + 7, sq + 9)
            if (pawns & pawn_attacks_to_square_white(sq)) return true;
        }

        if (rook_attacks(sq, position.occupancy_all) & position.pieces[enemy_color][ROOK])
            return true;

        if (bishop_attacks(sq, position.occupancy_all) & position.pieces[enemy_color][BISHOP])
            return true;

        if (queen_attacks(sq, position.occupancy_all) & position.pieces[enemy_color][QUEEN])
            return true;

        return false;
    }

    bool Board::Impl::is_king_under_attack(const Color king_color) const {
        const Color enemy_color = COLORS[king_color ^ 1];
        const Square king = find_king(king_color);
        return is_square_attacked_by(king, enemy_color);
    }

    uint8_t Board::Impl::calculate_new_castle_rights(const Move move) const
    {
        uint8_t rights = position.castle_rights;

        const Square from = move.from();
        const Square to   = move.to();

        const auto piece = get_piece_at(to);
        if (!piece) return rights;

        const Color color = piece->color;
        const PieceType type = piece->type;

        const auto captured_piece = undo_history.back().captured_piece;


        // ------------------------------------------------
        // King moves -> lose both rights
        // Rook moves -> lose that side
        // ------------------------------------------------
        if (type == KING) {
            rights &= (color == WHITE) ? BLACK_CASTLE_MASK : WHITE_CASTLE_MASK;
        }
        else if (type == ROOK)
        {
            if (from == H1) rights &= ALL_CASTLE_RIGHTS ^ WHITE_KINGSIDE;
            if (from == A1) rights &= ALL_CASTLE_RIGHTS ^ WHITE_QUEENSIDE;
            if (from == H8) rights &= ALL_CASTLE_RIGHTS ^ BLACK_KINGSIDE;
            if (from == A8) rights &= ALL_CASTLE_RIGHTS ^ BLACK_QUEENSIDE;
        }

        // ------------------------------------------------
        // Rook captured -> lose that side
        // ------------------------------------------------
        if (captured_piece && captured_piece->type == ROOK) {
            if (to == H1 && captured_piece->color == WHITE) rights &= ALL_CASTLE_RIGHTS ^ WHITE_KINGSIDE;
            if (to == A1 && captured_piece->color == WHITE) rights &= ALL_CASTLE_RIGHTS ^ WHITE_QUEENSIDE;
            if (to == H8 && captured_piece->color == BLACK) rights &= ALL_CASTLE_RIGHTS ^ BLACK_KINGSIDE;
            if (to == A8 && captured_piece->color == BLACK) rights &= ALL_CASTLE_RIGHTS ^ BLACK_QUEENSIDE;
        }

        return rights;
    }

    std::optional<Square> Board::Impl::calculate_new_en_passant(const Move move) {
        const auto piece_opt = get_piece_at(move.to());
        assert(piece_opt.has_value());

        if (move.flag() != MoveFlag::NORMAL || piece_opt->type != PAWN) return std::nullopt;

        const auto from_rank = square_rank(move.from());
        const auto to_rank = square_rank(move.to());

        if (std::abs(from_rank - to_rank) != 2) return std::nullopt;

        const int offset = (to_rank > from_rank) ? -8 : 8;
        Square ep_sq = SQUARES[move.to() + offset];

        // Validate: there must be an enemy pawn that can actually capture
        const Color moving_color = position.side_to_move;  // Current side (before side switch)
        const Color enemy_color = COLORS[moving_color ^ 1];
        const Bitboard enemy_pawns = position.pieces[enemy_color][PAWN];

        // Enemy pawn must be on the same rank as the moved pawn, adjacent file
        const Rank pawn_rank = square_rank(move.to());

        // Check left and right of en passant square
        for (int i = -1; i <= 1; i += 2)
        {
            const int sq = move.to() + i;
            if (sq < A1 || sq > H8) continue;
            if (square_rank((Square)sq) != pawn_rank) continue;
            if (!internal::get_bit(enemy_pawns, SQUARES[sq])) continue;

            return ep_sq;
        }

        return std::nullopt;
    }

    void Board::Impl::remove_piece(const Color color, const PieceType type, const Square sq) {
        internal::toggle_bit(position.pieces[color][type], sq);
    }

    void Board::Impl::place_piece(const Color color, const PieceType type, const Square sq) {
        internal::toggle_bit(position.pieces[color][type], sq);
    }

    void Board::Impl::move_piece(const Color color, const PieceType type, const Square from, const Square to) {
        remove_piece(color, type, from);
        place_piece(color, type, to);
    }

    void Board::Impl::make_move(const Move& move)
    {
        const Square from = move.from();
        const Square to   = move.to();

        const auto piece_opt = get_piece_at(from);
        assert(piece_opt.has_value());

        const Piece piece = piece_opt.value();
        const auto [color, type] = piece;
        const Color enemy = COLORS[color ^ 1];

        // --- Save undo state BEFORE mutating ---
        const auto captured_piece = move.is_en_passant() ? std::optional(Piece{enemy, PAWN}) : get_piece_at(to);
        const MoveUndo undo{
            .move              = move,
            .captured_piece    = captured_piece,
            .old_castle_rights = position.castle_rights,
            .old_en_passant    = position.en_passant_square,
            .old_halfmove_clock = position.halfmove_clock,
            .old_hash          = position.zobrist_hash
        };

        undo_history.push_back(undo);

        // ------------------------------------------------
        // 1. Handle capture
        // ------------------------------------------------
        if (move.is_en_passant())
        {
            assert(type == PAWN);

            const int offset = (color == WHITE) ? -8 : +8;
            const Square ep_sq = position.en_passant_square.value();

            if (!get_piece_at(SQUARES[ep_sq + offset]).has_value()) { asm("int3") ;}
            assert(get_piece_at(SQUARES[ep_sq + offset]).has_value() && "Expected to capture a pawn en passant, but no pawn found");
            remove_piece(enemy, PAWN, SQUARES[ep_sq + offset]);
        }
        else if (captured_piece.has_value() && move.is_capture())
        {
            assert(!move.is_en_passant() && "En passant captures should be handled in the previous block");

            if (!captured_piece.has_value()) {
                std::cout << "Error: Expected a piece to be captured, but no piece found on the destination square." << std::endl;
                std::cout << "Current fen: " << position_to_fen() << std::endl;
                std::cout << "Current position:" << board_to_ascii() << std::endl;
            }

            assert(captured_piece.has_value());

            const auto [enemy_color, enemy_type] = captured_piece.value();
            assert(enemy_type != KING);  // Can't capture the king
            remove_piece(enemy_color, enemy_type, to);
        }

        // ------------------------------------------------
        // 2. Move piece (handle promotion correctly)
        // ------------------------------------------------
        remove_piece(color, type, from);

        if (move.is_promotion())
            place_piece(color, move.promotion(), to);
        else
            place_piece(color, type, to);

        // ------------------------------------------------
        // 3. Castling (move rook)
        // ------------------------------------------------
        if (move.is_castling()) {
            const auto [rook_from, rook_to] = castling_rook_squares(to);
            move_piece(color, ROOK, rook_from, rook_to);
        }

        // ------------------------------------------------
        // 4. Update state
        // ------------------------------------------------
        const uint8_t new_castle = calculate_new_castle_rights(move);
        const auto    new_ep     = calculate_new_en_passant(move);

        position.zobrist_hash = ZobristHasher::update(
            position.zobrist_hash,
            move,
            piece,
            undo.captured_piece,
            position.castle_rights,
            new_castle,
            position.en_passant_square,
            new_ep
        );

        position.castle_rights     = new_castle;
        position.en_passant_square = new_ep;

        const bool resets_clock = (type == PAWN) || move.is_capture();
        position.halfmove_clock = resets_clock ? 0 : position.halfmove_clock + 1;

        position.side_to_move = enemy;

        if (position.side_to_move == WHITE)
            ++position.fullmove_number;

        update_occupancy();
    }

    void Board::Impl::undo_move()
    {
        const MoveUndo undo = undo_history.back();
        undo_history.pop_back();

        const Move&  move = undo.move;
        const Square from = move.from();
        const Square to   = move.to();

        // Piece currently on `to`
        const auto piece_opt = get_piece_at(to);
        assert(piece_opt.has_value());

        const auto [color, type] = piece_opt.value();
        const Color enemy = COLORS[color ^ 1];

        // ------------------------------------------------
        // 1. Move piece back
        // ------------------------------------------------
        if (move.is_promotion())
        {
            // Remove promoted piece
            remove_piece(color, move.promotion(), to);

            // Restore pawn
            place_piece(color, PAWN, from);
        }
        else
        {
            move_piece(color, type, to, from);
        }

        // ------------------------------------------------
        // 2. Restore captured piece
        // ------------------------------------------------
        if (move.is_en_passant())
        {
            // Captured pawn was NOT on `to`
            const int offset = (color == WHITE) ? -8 : +8;
            const Square ep_sq = undo.old_en_passant.value();

            place_piece(enemy, PAWN, SQUARES[ep_sq + offset]);
        }
        else if (undo.captured_piece.has_value() && move.is_capture())
        {
            assert(!move.is_en_passant() && "En passant captures should be handled in the previous block");
            assert(piece_opt.has_value() && "Expected a piece on the destination square for a capture move during undo");

            const auto [cap_color, cap_type] =
                undo.captured_piece.value();

            place_piece(cap_color, cap_type, to);
        }

        // ------------------------------------------------
        // 3. Undo castling rook move
        // ------------------------------------------------
        if (move.is_castling())
        {
            const auto [rook_from, rook_to] =
                castling_rook_squares(to);

            move_piece(color, ROOK, rook_to, rook_from);
        }

        // ------------------------------------------------
        // 4. Restore metadata
        // ------------------------------------------------
        position.zobrist_hash      = undo.old_hash;
        position.castle_rights     = undo.old_castle_rights;
        position.en_passant_square = undo.old_en_passant;
        position.halfmove_clock    = undo.old_halfmove_clock;

        position.side_to_move = color;

        if (position.side_to_move == BLACK)
            --position.fullmove_number;

        update_occupancy();
    }

    void Board::Impl::make_null_move() {
        // Save state BEFORE mutating
        const MoveUndo undo{
            .move              = INVALID_MOVE,  // Marker for null move
            .captured_piece    = std::nullopt,
            .old_castle_rights = position.castle_rights,
            .old_en_passant    = position.en_passant_square,
            .old_halfmove_clock = position.halfmove_clock,
            .old_hash          = position.zobrist_hash
        };
        undo_history.push_back(undo);

        // Switch sides and clear en passant
        position.en_passant_square = std::nullopt;
        position.side_to_move = COLORS[position.side_to_move ^ 1];
        position.halfmove_clock++;

        // Simple approach: recompute hash
        position.zobrist_hash = ZobristHasher::toggle_side_to_move(position.zobrist_hash);

        update_occupancy();
    }

    void Board::Impl::undo_null_move() {
        const MoveUndo undo = undo_history.back();
        undo_history.pop_back();

        position.zobrist_hash      = undo.old_hash;
        position.en_passant_square = undo.old_en_passant;
        position.halfmove_clock    = undo.old_halfmove_clock;
        position.side_to_move      = COLORS[position.side_to_move ^ 1];

        update_occupancy();
    }

    std::pair<Square, Square> Board::Impl::castling_rook_squares(const Square king_to)
    {
        switch (king_to) {
            case G1: return {H1, F1};  // White kingside
            case C1: return {A1, D1};  // White queenside
            case G8: return {H8, F8};  // Black kingside
            case C8: return {A8, D8};  // Black queenside
            default: throw std::logic_error("Invalid castling king destination");
        }
    }

    Square Board::Impl::find_king(const Color color) const {
        const Bitboard king_bb = position.pieces[color][KING];
        // if (king_bb == 0) {
        //     std::cout << "Error: No king found for color " << (color == WHITE ? "white" : "black") << std::endl;
        //     std::cout << "Current fen: " << board_to_fen() << std::endl;
        //     std::cout << "Current position:" << board_to_ascii() << std::endl;
        // }
        assert(king_bb != 0); // Always expect king to be present
        return (Square)internal::lsb(king_bb);
    }


    void Board::Impl::update_occupancy() {
        position.occupancy[WHITE] = 0;
        position.occupancy[BLACK] = 0;
        position.occupancy_all = 0;

        for (int piece = 0; piece < 6; ++piece) {
            position.occupancy[WHITE] |= position.pieces[WHITE][piece];
            position.occupancy[BLACK] |= position.pieces[BLACK][piece];
        }

        position.occupancy_all = position.occupancy[WHITE] | position.occupancy[BLACK];
    }

    void Board::Impl::parse_board(const std::string_view& board_str, Bitboard pieces[2][6]) {
        // Initialize all bitboards to 0
        for (int i = 0; i < 2; ++i) {
            for (int j = 0; j < 6; ++j) {
                pieces[i][j] = 0;
            }
        }

        int square = 56;  // Start at A8 (square 56, top-left)

        for (const char c : board_str) {
            if (c == '/') {
                // Move to next rank (down 2 ranks, back to a-file)
                square -= 16;
                continue;
            }

            if (std::isdigit(c)) {
                // Skip empty squares
                square += (c - '0');
                continue;
            }

            // It's a piece
            const Color color = std::isupper(c) ? WHITE : BLACK;
            const char piece_char = std::tolower(c);

            PieceType piece_type;
            switch (piece_char) {
            case 'p': piece_type = PAWN;   break;
            case 'n': piece_type = KNIGHT; break;
            case 'b': piece_type = BISHOP; break;
            case 'r': piece_type = ROOK;   break;
            case 'q': piece_type = QUEEN;  break;
            case 'k': piece_type = KING;   break;
            default: throw std::logic_error("Unknown piece");
            }

            // Set this bit in the appropriate bitboard
            pieces[color][piece_type] |= (1ULL << square);
            square++;
        }
    }

    void Board::Impl::parse_fen(const std::string& fen) {
        undo_history.clear();
        // Example: "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"

        std::istringstream iss(fen);
        std::string board_part, side_part, castle_part, ep_part, hm_part, fm_part;

        iss >> board_part >> side_part >> castle_part >> ep_part >> hm_part >> fm_part;

        // Parse board (process from rank 8 down to rank 1)
        parse_board(board_part, position.pieces);

        // Parse side to move
        if (side_part.length() != 1)
            throw std::invalid_argument("Invalid turn");
        if (side_part.find('w') != std::string::npos)
            position.side_to_move = WHITE;
        else if (side_part.find('b') != std::string::npos)
            position.side_to_move = BLACK;
        else
            throw std::invalid_argument("Invalid turn");

        // Parse castling rights
        position.castle_rights = 0;
        if (castle_part.find('K') != std::string::npos)
            position.castle_rights |= 0b0001;  // White kingside
        if (castle_part.find('Q') != std::string::npos)
            position.castle_rights |= 0b0010;  // White queenside
        if (castle_part.find('k') != std::string::npos)
            position.castle_rights |= 0b0100;  // Black kingside
        if (castle_part.find('q') != std::string::npos)
            position.castle_rights |= 0b1000;  // Black queenside

        // Parse en passant
        position.en_passant_square = ep_part == "-" ? std::nullopt : std::optional(parse_square(ep_part));

        // Parse halfmove/fullmove clocks
        position.halfmove_clock = std::stoi(hm_part);
        position.fullmove_number = std::stoi(fm_part);

        // Compute zobrist hash
        position.zobrist_hash = ZobristHasher::compute(position);

        update_occupancy();
    }

    std::string Board::Impl::board_to_fen() const {
        std::string fen;

        for (const auto rank : RANKS | std::views::reverse) {  // RANK_8 to RANK_1
            int empty_count = 0;

            for (const auto file : FILES) {
                const auto sq = SQUARES[file + rank * 8];

                if (const auto piece = get_piece_at(sq)) {
                    // Square is occupied
                    if (empty_count > 0) {
                        fen += std::to_string(empty_count);
                        empty_count = 0;
                    }
                    fen += piece->to_char();
                } else {
                    // Square is empty
                    empty_count++;
                }
            }

            // Add empty count at end of rank
            if (empty_count > 0)
                fen += std::to_string(empty_count);

            // Add rank separator
            if (rank > RANK_1)
                fen += '/';
        }

        return fen;
    }

    std::string Board::Impl::position_to_fen() const
    {
        const auto ep_sq = position.en_passant_square;

        std::string fen = board_to_fen();
        fen += std::format(" {}", position.side_to_move == WHITE ? 'w' : 'b');
        fen += std::format(" {}", castle_rights_to_string(position.castle_rights));
        fen += std::format(" {}", ep_sq ? square_name(ep_sq.value()) : "-");
        fen += std::format(" {}", position.halfmove_clock);
        fen += std::format(" {}", position.fullmove_number);

        return fen;
    }

    void Board::Impl::reset() {
        parse_board(DEFAULT_BOARD, position.pieces);

        position.side_to_move = WHITE;
        position.castle_rights = 0b1111;
        position.en_passant_square = std::nullopt;
        position.halfmove_clock = 0;
        position.fullmove_number = 1;

        position.zobrist_hash = ZobristHasher::compute(position);

        update_occupancy();

        undo_history.clear();
    }

    std::string Board::Impl::castle_rights_to_string(const uint8_t castle_rights) const {
        std::string str;
        if (castle_rights == 0) str += '-';
        else {
            if (castle_rights & 0b0001) str += 'K';
            if (castle_rights & 0b0010) str += 'Q';
            if (castle_rights & 0b0100) str += 'k';
            if (castle_rights & 0b1000) str += 'q';
        }
        return str;
    }

    std::string Board::Impl::board_to_ascii() const
    {
        std::string ascii;

        for (const auto rank : RANKS | std::views::reverse) {
            for (const auto file : FILES) {
                const auto sq = SQUARES[file + rank * 8];
                const auto p = get_piece_at(sq);

                ascii += p ? p->to_char() : '.';
                ascii += ' ';
            }

            ascii += rank_name(rank);
            ascii += '\n';
        }

        for (auto it = FILES.cbegin(); it != FILES.cend(); ++it) {
            ascii += file_name(*it);
            if (std::next(it) != FILES.cend())
                ascii += ' ';
        }

        return ascii;
    }

    std::optional<Piece> Board::Impl::get_piece_at(const Square sq) const {
        for (const auto color : COLORS)
            for (const auto type : PIECE_TYPES)
                if (internal::get_bit(position.pieces[color][type], sq))
                    return {{color, type}};
        return std::nullopt;
    }

    std::vector<Square> Board::Impl::pieces_of_color(const Color color) const {
        std::vector<Square> squares;

        for (const auto type : PIECE_TYPES) {
            Bitboard bb = position.pieces[color][type];
            while (bb) {
                int sq = internal::lsb(bb);
                squares.push_back((Square)sq);
                bb &= bb - 1;  // Pop LSB
            }
        }

        return squares;
    }

    std::vector<Square> Board::Impl::pieces_of_type(const Color color, const PieceType type) const {
        std::vector<Square> squares;
        Bitboard bb = position.pieces[color][type];

        while (bb) {
            int sq = internal::lsb(bb);
            squares.push_back((Square)sq);
            bb &= bb - 1;  // Pop LSB
        }

        return squares;
    }

    void Board::Impl::generate_all_moves(MoveList& moves, const bool clear = true) {
        MoveList pseudo_legal;
        generate_pseudo_legal_moves(pseudo_legal);

        if (clear) moves.clear();

        // Filter each move for legality
        for (const auto& move : pseudo_legal)
            if (is_legal_move(move)) moves.add(move);
    }

    bool Board::Impl::is_legal_move(const Move move) {
        const Color color = position.side_to_move;

        make_move(move);

        // After apply_move(), side_to_move has switched to the opponent
        // We need to check if OUR king (the side that just moved) is in check
        const bool check = is_in_check(color);

        undo_move();

        return !check;
    }

    bool Board::Impl::is_in_check(const Color color) const {
        return is_king_under_attack(color);
    }

    bool Board::Impl::is_stalemate() {
       const Color color = position.side_to_move;
        if (is_in_check(color)) return false;

        MoveList moves;
        generate_all_moves(moves);
        return moves.empty();
    }

    bool Board::Impl::is_checkmate() {
        const Color color = position.side_to_move;
        if (!is_in_check(color)) return false;

        MoveList moves;
        generate_all_moves(moves);
        return moves.empty();
    }

    std::string Board::Impl::move_to_san(const Move& move) {
        if (!move.is_valid())
            return "--";

        std::string san;

        const Square from = move.from();
        const Square to = move.to();
        Rank from_rank = square_rank(from);
        File from_file = square_file(from);
        File to_file = square_file(to);

        // Get moving piece - must exist
        auto moving_piece = get_piece_at(from);
        if (!moving_piece) {
            return "--";  // Invalid: no piece to move
        }

        const Piece piece = moving_piece.value();
        const PieceType type = piece.type;

        // --------------------------------------------------
        // Castling
        // --------------------------------------------------
        if (move.is_castling()) {
            if (to_file < from_file)
                return "O-O-O";
            return "O-O";
        }

        // --------------------------------------------------
        // Piece letter (not pawn)
        // --------------------------------------------------
        if (type != PAWN) {
            // Get uppercase letter for piece
            switch (type) {
                case KNIGHT: san += "N"; break;
                case BISHOP: san += "B"; break;
                case ROOK:   san += "R"; break;
                case QUEEN:  san += "Q"; break;
                case KING:   san += "K"; break;
                default: break;
            }

            // --------------------------------------------------
            // Disambiguation
            // --------------------------------------------------
            MoveList legal_moves;
            generate_all_moves(legal_moves);

            bool same_file = false;
            bool same_rank = false;
            bool ambiguous = false;

            for (const auto& other_move : legal_moves) {
                if (other_move == move)
                    continue;

                // Check if another piece of same type can move to same square
                const auto other_piece = get_piece_at(other_move.from());

                if (!other_piece || other_piece->type != type)
                    continue;

                if (other_move.to() == to) {
                    ambiguous = true;

                    if (square_file(other_move.from()) == from_file)
                        same_file = true;

                    if (square_rank(other_move.from()) == from_rank)
                        same_rank = true;
                }
            }

            // Add disambiguation if needed
            if (ambiguous) {
                if (!same_file) {
                    // Different files: add file letter
                    san += file_name(from_file);
                } else if (!same_rank) {
                    // Same file, different rank: add rank number
                    san += rank_name(from_rank);
                } else {
                    // Same file and rank (impossible, but be explicit): add both
                    san += file_name(from_file);
                    san += rank_name(from_rank);
                }
            }
        }
        else if (move.is_capture()) {
            // Pawn capture must include source file
            san += file_name(from_file);
        }

        // --------------------------------------------------
        // Capture marker
        // --------------------------------------------------
        if (move.is_capture())
            san += "x";

        // --------------------------------------------------
        // Destination square
        // --------------------------------------------------
        san += square_name(to);

        // --------------------------------------------------
        // Promotion
        // --------------------------------------------------
        if (move.is_promotion()) {
            san += "=";
            switch (move.promotion()) {
                case QUEEN:  san += "Q"; break;
                case ROOK:   san += "R"; break;
                case BISHOP: san += "B"; break;
                case KNIGHT: san += "N"; break;
                default: break;
            }
        }

        // --------------------------------------------------
        // Check / Mate suffix
        // --------------------------------------------------
        make_move(move);

        if (is_checkmate())
            san += "#";
        else if (is_in_check(position.side_to_move))
            san += "+";

        undo_move();

        return san;
    }

    // ============================================================================
    // Board Interface
    // ============================================================================

    Board::Board() : impl(std::make_unique<Impl>()) {}

    Board::~Board() = default;

    Board::Board(const Board& board): impl(std::make_unique<Impl>(*board.impl)) {}

    Board& Board::operator=(const Board& other)
    {
        if (this  != &other)
            impl = std::make_unique<Impl>(*other.impl);
        return  *this;
    }

    void Board::load_fen(const std::string& fen) const {
        impl->parse_fen(fen);
    }

    std::string Board::to_fen() const {
        return impl->position_to_fen();
    }

    void Board::reset() const {
        impl->reset();
    }

    std::optional<Piece> Board::piece_at(const Square sq) const {
        return impl->get_piece_at(sq);
    }

    std::vector<Square> Board::pieces_of_type(const Color color, const PieceType type) const {
        return impl->pieces_of_type(color, type);
    }

    std::vector<Square> Board::pieces_of_color(const Color color) const {
        return impl->pieces_of_color(color);
    }

    Color Board::side_to_move() const {
        return impl->position.side_to_move;
    }

    bool Board::can_castle_kingside(const Color color) const{
        const uint8_t mask = (color == WHITE) ? WHITE_KINGSIDE : BLACK_KINGSIDE;
        return (impl->position.castle_rights & mask) != 0;
    }

    bool Board::can_castle_queenside(const Color color) const {
        const uint8_t mask = (color == WHITE) ? WHITE_QUEENSIDE : BLACK_QUEENSIDE;
        return (impl->position.castle_rights & mask) != 0;
    }

    std::optional<Square> Board::en_passant_square() const {
        return impl->position.en_passant_square;
    }

    int Board::halfmove_clock() const {
        return impl->position.halfmove_clock;
    }

    int Board::fullmove_number() const {
        return impl->position.fullmove_number;
    }

    void Board::generate_moves(MoveList& moves, const bool clear) const {
        impl->generate_all_moves(moves, clear);
    }

    void Board::generate_captures(MoveList& moves, const bool clear) const {
        MoveList legal_moves;
        generate_moves(legal_moves);

        if (clear) moves.clear();
        for (const Move& move : legal_moves)
            if (move.is_capture()) moves.add(move);
    }

    void Board::generate_checks(MoveList& moves, const bool clear) const {
        impl->generate_checks(moves, clear);
    }

    bool Board::is_legal_move(const Move move) const {
        return impl->is_legal_move(move);
    }

    void Board::make_move(const Move move) {
        impl->make_move(move);
    }

    void Board::undo_move() {
        if (impl->undo_history.empty())
            throw std::runtime_error("No moves to undo");
        impl->undo_move();
    }

    void Board::make_null_move() {
        impl->make_null_move();
    }

    void Board::undo_null_move() {
        impl->undo_null_move();
    }

    std::vector<Move> Board::move_history() const {
        return impl->get_move_history();
    }

    void Board::clear_history() const {
        impl->undo_history.clear();
    }

    bool Board::is_in_check() const {
        const Color color = side_to_move();
        return impl->is_in_check(color);
    }

    bool Board::is_checkmate() const {
        return impl->is_checkmate();
    }

    bool Board::is_draw() const {
        return is_stalemate() || is_50_move_draw() || is_threefold_repetition();
    }

    bool Board::is_stalemate() const {
        return impl->is_stalemate();
    }

    bool Board::is_50_move_draw() const {
        return impl->position.halfmove_clock >= 100;
    }

    int Board::position_repetitions() const {
        return  std::ranges::count_if(impl->undo_history,
             [current_hash = impl->position.zobrist_hash](const MoveUndo& undo) {
                     return undo.old_hash == current_hash;
                 });
    }

    bool Board::is_threefold_repetition() const {
        return position_repetitions() >= 2;
    }

    bool Board::is_game_over() const {
        return is_checkmate() || is_stalemate() || is_50_move_draw() || is_threefold_repetition();
    }

    std::optional<double> Board::game_result() const {
        if (is_checkmate()) // If white is to move and in checkmate, black won
            return (impl->position.side_to_move == WHITE) ? 0.0 : 1.0;

        if (is_stalemate() || is_50_move_draw() || is_threefold_repetition())
            return 0.5;

        return std::nullopt;
    }

    std::string Board::to_string() const {
        return impl->board_to_ascii();
    }

    uint64_t Board::zobrist_hash() const {
        return impl->position.zobrist_hash;
    }

    bool Board::is_valid_position() const {
        // TODO: Implement position validation
        return true;
    }

    std::string Board::move_to_san(const Move& move) {
        return impl->move_to_san(move);
    }

}  // namespace chess

std::ostream& operator<<(std::ostream& os, const chess::Board& board)
{
    os << board.to_string();
    return os;
}
