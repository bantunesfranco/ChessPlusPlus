#include "chess/Eval.hpp"

#include <algorithm>

#include "internal/BoardImpl.hpp"
#include "internal/Evaluation.hpp"

namespace chess
{
    namespace internal
    {
        int game_phase(const Position& pos)
        {
            const auto count = [&](const PieceType type) {
                return popcount(pos.pieces[0][(int)type] | pos.pieces[1][(int)type]);
            };
            const int pieces = count(PieceType::KNIGHT) + count(PieceType::BISHOP)
                             + count(PieceType::ROOK) * 2 + count(PieceType::QUEEN) * 4;
            return std::min(pieces, 24) * 256 / 24;
        }

        namespace
        {
            /// A bonus for the middlegame and one for the endgame. The game phase decides
            /// how much each counts.
            struct Term
            {
                int mg = 0;
                int eg = 0;

                constexpr Term& operator+=(const Term other) { mg += other.mg; eg += other.eg; return *this; }
                friend constexpr Term operator*(const Term t, const int n) { return {t.mg * n, t.eg * n}; }
                friend constexpr Term operator-(const Term a, const Term b) { return {a.mg - b.mg, a.eg - b.eg}; }
            };

            // Pawns
            constexpr Term PASSED_PAWN[8] = {{}, {0, 5}, {0, 10}, {10, 25}, {25, 45}, {45, 75}, {70, 110}, {}};  // by rank
            constexpr Term ISOLATED_PAWN = {-10, -15};
            constexpr Term DOUBLED_PAWN = {-8, -18};

            // Pieces
            constexpr Term BISHOP_PAIR = {25, 45};
            constexpr Term ROOK_OPEN_FILE = {20, 10};
            constexpr Term ROOK_HALF_OPEN_FILE = {10, 5};

            /// For every square a piece can go to beyond (or short of) a typical number
            struct Mobility { Term per_square; int typical; };
            constexpr Mobility KNIGHT_MOBILITY = {{4, 4}, 4};
            constexpr Mobility BISHOP_MOBILITY = {{4, 4}, 6};
            constexpr Mobility ROOK_MOBILITY = {{2, 4}, 7};
            constexpr Mobility QUEEN_MOBILITY = {{1, 2}, 14};

            // King safety
            constexpr Term MISSING_SHIELD_PAWN = {-15, 0};
            constexpr int KNIGHT_ATTACK = 2, BISHOP_ATTACK = 2, ROOK_ATTACK = 3, QUEEN_ATTACK = 5;
            constexpr int MAX_KING_ATTACK = 300;

            constexpr Bitboard FILE_A = 0x0101010101010101ULL;
            constexpr Bitboard FILE_H = FILE_A << 7;

            constexpr Bitboard file_of(const int sq) { return FILE_A << (sq & 7); }

            constexpr Bitboard adjacent_files(const int sq)
            {
                const Bitboard file = file_of(sq);
                return ((file & ~FILE_A) >> 1) | ((file & ~FILE_H) << 1);
            }

            /// All ranks in front of a square, seen from one side
            constexpr Bitboard ranks_ahead(const int sq, const Color color)
            {
                const int rank = sq >> 3;
                if (color == Color::BLACK) return (1ULL << (8 * rank)) - 1;
                return rank == 7 ? 0 : ~0ULL << (8 * (rank + 1));
            }

            constexpr Bitboard pawn_attacks(const Bitboard pawns, const Color color)
            {
                return color == Color::WHITE ? ((pawns & ~FILE_A) << 7) | ((pawns & ~FILE_H) << 9)
                                             : ((pawns & ~FILE_A) >> 9) | ((pawns & ~FILE_H) >> 7);
            }

            Term evaluate_pawns(const Position& pos, const Color us)
            {
                const Bitboard ours = pos.pieces[(int)us][(int)PieceType::PAWN];
                const Bitboard theirs = pos.pieces[(int)opposite(us)][(int)PieceType::PAWN];

                Term total;
                Bitboard bb = ours;
                while (bb) {
                    const int sq = pop_lsb(bb);
                    const Bitboard ahead = ranks_ahead(sq, us);
                    const bool doubled = ours & ahead & file_of(sq);
                    if (doubled) total += DOUBLED_PAWN;
                    if (!(ours & adjacent_files(sq))) total += ISOLATED_PAWN;
                    if (!doubled && !(theirs & ahead & (file_of(sq) | adjacent_files(sq))))
                        total += PASSED_PAWN[us == Color::WHITE ? sq >> 3 : 7 - (sq >> 3)];
                }
                return total;
            }

            /// Mobility and rook files, and how strongly the pieces attack the enemy king
            Term evaluate_pieces(const Position& pos, const Color us)
            {
                const Color them = opposite(us);
                const auto& pieces = pos.pieces[(int)us];
                const Bitboard our_pawns = pieces[(int)PieceType::PAWN];
                const Bitboard their_pawns = pos.pieces[(int)them][(int)PieceType::PAWN];

                // Squares that are taken or guarded by pawns are not worth much to a piece
                const Bitboard available = ~(pos.occupancy[(int)us] | pawn_attacks(their_pawns, them));
                const auto king = lsb(pos.pieces[(int)them][(int)PieceType::KING]);
                const Bitboard king_zone = KING_ATTACKS[king] | (1ULL << king);

                Term total;
                int king_attack = 0, king_attackers = 0;
                const auto add_piece = [&](const Bitboard attacks, const Mobility& mobility, const int attack_weight) {
                    total += mobility.per_square * (popcount(attacks & available) - mobility.typical);
                    if (const Bitboard near_king = attacks & king_zone) {
                        ++king_attackers;
                        king_attack += attack_weight * popcount(near_king);
                    }
                };

                for (Bitboard bb = pieces[(int)PieceType::KNIGHT]; bb;)
                    add_piece(KNIGHT_ATTACKS[pop_lsb(bb)], KNIGHT_MOBILITY, KNIGHT_ATTACK);
                for (Bitboard bb = pieces[(int)PieceType::BISHOP]; bb;)
                    add_piece(bishop_attacks((Square)pop_lsb(bb), pos.occupancy_all), BISHOP_MOBILITY, BISHOP_ATTACK);
                for (Bitboard bb = pieces[(int)PieceType::ROOK]; bb;) {
                    const int sq = pop_lsb(bb);
                    add_piece(rook_attacks((Square)sq, pos.occupancy_all), ROOK_MOBILITY, ROOK_ATTACK);
                    if (!(our_pawns & file_of(sq)))
                        total += their_pawns & file_of(sq) ? ROOK_HALF_OPEN_FILE : ROOK_OPEN_FILE;
                }
                for (Bitboard bb = pieces[(int)PieceType::QUEEN]; bb;)
                    add_piece(queen_attacks((Square)pop_lsb(bb), pos.occupancy_all), QUEEN_MOBILITY, QUEEN_ATTACK);

                if (popcount(pieces[(int)PieceType::BISHOP]) >= 2) total += BISHOP_PAIR;

                // One attacker alone rarely achieves anything; several together get
                // dangerous quickly
                if (king_attackers >= 2) total += Term{std::min(king_attack * king_attack / 4, MAX_KING_ATTACK), 0};
                return total;
            }

            Term evaluate_king_shelter(const Position& pos, const Color us)
            {
                const int king = lsb(pos.pieces[(int)us][(int)PieceType::KING]);
                const Bitboard pawns = pos.pieces[(int)us][(int)PieceType::PAWN];

                // The two ranks in front of the king, on its file and the ones beside it
                const Bitboard front = us == Color::WHITE ? 0xFFFFULL << 8 : 0xFFFFULL << 40;
                const Bitboard home = us == Color::WHITE ? 0xFFFFULL : 0xFFFFULL << 48;
                const Bitboard files = file_of(king) | adjacent_files(king);
                // Away from its first two ranks the king is not sheltered at all
                const Bitboard shield = (1ULL << king) & home ? pawns & front & ranks_ahead(king, us) : 0;

                Term total;
                for (int file = 0; file < 8; ++file)
                    if ((files & (FILE_A << file)) && !(shield & (FILE_A << file))) total += MISSING_SHIELD_PAWN;
                return total;
            }

            Term evaluate_side(const Position& pos, const Color us, const PieceSquareTables& pst)
            {
                Term total;
                for (int type = 0; type < 6; ++type) {
                    Bitboard bb = pos.pieces[(int)us][type];
                    while (bb) {
                        const auto sq = (Square)pop_lsb(bb);
                        total += Term{PIECE_VALUES[type] + pst.get_midgame_value((PieceType)type, sq, us),
                                      PIECE_VALUES[type] + pst.get_endgame_value((PieceType)type, sq, us)};
                    }
                }
                total += evaluate_pawns(pos, us);
                total += evaluate_pieces(pos, us);
                total += evaluate_king_shelter(pos, us);
                return total;
            }
        }

        Score evaluate(const Position& pos, const PieceSquareTables& pst)
        {
            const Color us = pos.side_to_move;
            const Term score = evaluate_side(pos, us, pst) - evaluate_side(pos, opposite(us), pst);
            const int phase = game_phase(pos);
            return (score.mg * phase + score.eg * (256 - phase)) / 256;
        }
    }

    class Evaluator::Impl
    {
        public:
            PieceSquareTables pst;
    };

    Evaluator::Evaluator() : impl(std::make_unique<Impl>()) {}

    Evaluator::Evaluator(const PieceSquareTables& pst) : impl(std::make_unique<Impl>(pst)) {}

    Evaluator::~Evaluator() = default;

    Evaluator::Evaluator(Evaluator&& other) noexcept = default;

    Evaluator& Evaluator::operator=(Evaluator&& other) noexcept = default;

    Score Evaluator::evaluate(const Board& board) const
    {
        return internal::evaluate(internal::BoardAccess::position(board), impl->pst);
    }

    Score Evaluator::evaluate_white(const Board& board) const
    {
        const Score score = evaluate(board);
        return board.side_to_move() == Color::WHITE ? score : -score;
    }

    Score Evaluator::material_count(const Board& board) const
    {
        const internal::Position& pos = internal::BoardAccess::position(board);
        const int us = (int)pos.side_to_move;
        Score material = 0;
        for (int type = 0; type < 6; ++type)
            material += PIECE_VALUES[type] * (internal::popcount(pos.pieces[us][type]) - internal::popcount(pos.pieces[1 - us][type]));
        return material;
    }

    double Evaluator::get_phase(const Board& board) const
    {
        return internal::game_phase(internal::BoardAccess::position(board)) / 256.0;
    }

}
