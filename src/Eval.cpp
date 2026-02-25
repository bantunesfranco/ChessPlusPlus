#include "chess/Eval.hpp"

#include "chess/PieceSquareTables.hpp"

namespace chess
{
    class Evaluator::Impl
    {
        private:
            const PieceSquareTables pst;

        public:
            Impl() : pst(PieceSquareTables()) {};
            explicit Impl(const PieceSquareTables& pst) : pst(pst) {}

            Score evaluate(const Board& board);
            Score get_material(const Board& board, Color color);
            double get_game_phase(const Board& board);

    };

    Score Evaluator::Impl::evaluate(const Board& board) {
        if (board.is_checkmate()) // If white is to move and in checkmate, black won
            return (board.side_to_move() == WHITE) ? -CHECKMATE : CHECKMATE;

        if (board.is_draw())
            return 0;

        Score score = 0;
        const double phase = get_game_phase(board);

        // Evaluate material and position
        for (const Color color : COLORS) {
            const int sign = (color == WHITE) ? 1 : -1;

            for (const PieceType pt : PIECE_TYPES) {
                const auto piece_squares = board.pieces_of_type(color, pt);
                for (const Square sq : piece_squares) {
                    score += (sign * (PIECE_VALUES[pt] + pst.get_value(pt, sq, color, phase)));
                }
            }
        }

        return score;//(board.side_to_move() == WHITE) ? score : -score;
    }

    Score Evaluator::Impl::get_material(const Board& board, const Color color)
    {
        Score material = 0;
        for (const auto sq : board.pieces_of_color(color)) {
            const auto piece = board.piece_at(sq);
            material += PIECE_VALUES[piece->type];
        }
        return material;
    }

    double Evaluator::Impl::get_game_phase(const Board& board)
    {
        int pieces = 0;

        for (const Color color : COLORS) {
            pieces += board.pieces_of_type(color, KNIGHT).size();
            pieces += board.pieces_of_type(color, BISHOP).size();
            pieces += board.pieces_of_type(color, ROOK).size() * 2;
            pieces += board.pieces_of_type(color, QUEEN).size() * 4;
        }

        return static_cast<double>(std::min(pieces, 24) * 256) / 24.0;
    }

    Evaluator::Evaluator() : impl(std::make_unique<Impl>()) {}

    Evaluator::Evaluator(const PieceSquareTables& pst): impl(std::make_unique<Impl>(pst)) {}

    Evaluator::~Evaluator() = default;

    Score Evaluator::evaluate(const Board& board) const
    {
        return impl->evaluate(board);
    }

    Score Evaluator::material_count(const Board& board) const
    {
        return impl->get_material(board, board.side_to_move());
    }

    Score Evaluator::total_material_count(const Board& board) const
    {
        const Color player = board.side_to_move();
        const Color opponent = COLORS[player ^ 1];
        if (player == WHITE)
            return impl->get_material(board, player) - impl->get_material(board, opponent);
        return impl->get_material(board, opponent) - impl->get_material(board, player);
    }

    double Evaluator::get_phase(const Board& board) const
    {
        return impl->get_game_phase(board);
    }

}

















