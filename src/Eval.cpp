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

        Score evaluate(const Position& pos, const PieceSquareTables& pst)
        {
            const Color us = pos.side_to_move;
            Scorer white{pst, {}}, black{pst, {}};
            visit_terms(pos, white, black);
            const Term score = us == Color::WHITE ? white.total - black.total : black.total - white.total;
            const int phase = game_phase(pos);
            // Even absurd amounts of material must not look like a forced mate
            constexpr Score LIMIT = CHECKMATE - 101;
            return std::clamp((score.mg * phase + score.eg * (256 - phase)) / 256, -LIMIT, LIMIT);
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
