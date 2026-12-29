#include "chess/Eval.hpp"

#include <algorithm>

#include "internal/BoardImpl.hpp"
#include "internal/EvalTerms.hpp"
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
            /// Adds up the terms of one side
            struct Scorer
            {
                const PieceSquareTables& pst;
                Term total;

                template <size_t N>
                void add(const std::array<Term, N>& table, const int index = 0) { total += table[index]; }

                void add_square(const PieceType type, const Square sq, const Color color)
                {
                    total += {pst.get_midgame_value(type, sq, color), pst.get_endgame_value(type, sq, color)};
                }
            };
        }

        namespace
        {
            constexpr Bitboard DARK_SQUARES = 0xAA55AA55AA55AA55ULL;

            /// Pawns on one rook file and maybe bishops, but none that covers the corner where they
            /// promote. A king next to that corner can always step into it: the bishops do not
            /// attack it, and the other king would have to stand next to this one. In the corner
            /// it is never in check, so it is stalemate at worst, and whatever promotes there
            /// is taken. So it is a draw however many bishops and pawns there are.
            bool has_dead_rook_pawns(const Position& pos, const Color strong)
            {
                const auto& ours = pos.pieces[(int)strong];
                const auto& theirs = pos.pieces[(int)opposite(strong)];
                const Bitboard pawns = ours[(int)PieceType::PAWN], bishops = ours[(int)PieceType::BISHOP];
                const bool a_file = pawns && !(pawns & ~FILE_A), h_file = pawns && !(pawns & ~FILE_H);
                if ((!a_file && !h_file) || theirs[(int)PieceType::PAWN]) return false;
                if (pos.occupancy[(int)strong] != (pawns | bishops | ours[(int)PieceType::KING])) return false;

                const int corner = (strong == Color::WHITE ? 56 : 0) + (h_file ? 7 : 0);
                const bool dark = DARK_SQUARES >> corner & 1;
                if (bishops & (dark ? DARK_SQUARES : ~DARK_SQUARES)) return false;
                return king_distance(lsb(theirs[(int)PieceType::KING]), corner) <= 1;
            }
        }

        Term drawish_scale(const Position& pos, const Color strong)
        {
            const auto& ours = pos.pieces[(int)strong];
            const auto& theirs = pos.pieces[(int)opposite(strong)];
            const auto value = [](const PieceType type) { return PIECE_VALUES[(int)type]; };
            const auto piece_value = [&](const auto& side) {
                int sum = 0;
                for (int type = (int)PieceType::KNIGHT; type <= (int)PieceType::QUEEN; ++type)
                    sum += popcount(side[type]) * PIECE_VALUES[type];
                return sum;
            };

            // Without pawns, being up to a bishop ahead rarely wins
            if (!ours[(int)PieceType::PAWN])
            {
                const int our_value = piece_value(ours), their_value = piece_value(theirs);
                if (our_value - their_value <= value(PieceType::BISHOP))
                {
                    const int scale = our_value < value(PieceType::ROOK)      ? 0
                                      : their_value <= value(PieceType::BISHOP) ? 4
                                                                                : 14;
                    return {scale, scale};
                }
            }

            if (has_dead_rook_pawns(pos, strong)) return {0, 0};

            // Bishops that never meet: each side holds the squares of its color
            const Bitboard our_bishops = ours[(int)PieceType::BISHOP];
            const Bitboard their_bishops = theirs[(int)PieceType::BISHOP];
            if (popcount(our_bishops) == 1 && popcount(their_bishops) == 1 &&
                !(our_bishops & DARK_SQUARES) != !(their_bishops & DARK_SQUARES))
            {
                const bool only_bishops = piece_value(ours) == value(PieceType::BISHOP) &&
                                          piece_value(theirs) == value(PieceType::BISHOP);
                return {FULL_SCALE, only_bishops ? 22 : 44};
            }
            // The fewer pawns are left, the easier it is to trade or sacrifice for all of them
            return {FULL_SCALE, std::min(36 + 7 * popcount(ours[(int)PieceType::PAWN]), FULL_SCALE)};
        }

        namespace
        {
            /// Adds up everything but what the pieces are worth where they stand
            struct TermScorer
            {
                static constexpr bool KNOWS_PIECE_VALUES = true;
                Term total;

                template <size_t N>
                void add(const std::array<Term, N>& table, const int index = 0) { total += table[index]; }
            };

            /// From White's advantage to the score for the side to move
            Score finish(const Position& pos, const Term advantage)
            {
                const Color us = pos.side_to_move;
                Term score = us == Color::WHITE ? advantage : Term{} - advantage;
                const Term scale = drawish_scale(pos, score.eg > 0 ? us : opposite(us));
                score = {score.mg * scale.mg / FULL_SCALE, score.eg * scale.eg / FULL_SCALE};
                const int phase = game_phase(pos);
                // Even absurd amounts of material must not look like a forced mate
                constexpr Score LIMIT = CHECKMATE - 101;
                return std::clamp((score.mg * phase + score.eg * (256 - phase)) / 256, -LIMIT, LIMIT);
            }
        }

        Score evaluate(const Position& pos, const PieceSquareTables& pst)
        {
            Scorer white{pst, {}}, black{pst, {}};
            visit_terms(pos, white, black);
            return finish(pos, white.total - black.total);
        }

        Score evaluate(const Position& pos, PawnCache& cache)
        {
            PawnCache::Entry& pawns = cache.find(pos);
            const std::array<Bitboard, 2> key = {pos.pieces[0][(int)PieceType::PAWN],
                                                 pos.pieces[1][(int)PieceType::PAWN]};
            if (pawns.pawns != key)
            {
                TermScorer white{}, black{};
                pawns.pawns = key;
                pawns.passed = {visit_pawn_structure(pos, Color::WHITE, white),
                                visit_pawn_structure(pos, Color::BLACK, black)};
                pawns.score = white.total - black.total;
            }
            TermScorer white{pawns.score}, black{};
            white.total += pos.piece_values;
            visit_other_terms(pos, pawns.passed[0], pawns.passed[1], white, black);
            return finish(pos, white.total - black.total);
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
