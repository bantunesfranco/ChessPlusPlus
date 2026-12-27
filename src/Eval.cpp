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

        Score evaluate(const Position& pos, const PieceSquareTables& pst)
        {
            const int phase = game_phase(pos);
            Score score = 0;
            for (const Color color : {Color::WHITE, Color::BLACK}) {
                const int sign = color == pos.side_to_move ? 1 : -1;
                for (int type = 0; type < 6; ++type) {
                    Bitboard bb = pos.pieces[(int)color][type];
                    while (bb) {
                        const auto sq = (Square)pop_lsb(bb);
                        score += sign * (PIECE_VALUES[type] + pst.get_value((PieceType)type, sq, color, phase));
                    }
                }
            }
            return score;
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
