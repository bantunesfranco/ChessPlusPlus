#include "chess/Move.hpp"

namespace chess {

    std::string Move::to_uci() const {
        std::string uci = square_to_string(from()) + square_to_string(to());
        if (is_promotion()) uci += piece_to_char(make_piece(Color::BLACK, promotion()));  // lower case
        return uci;
    }

    Move Move::from_uci(const std::string& uci_str) {
        if (uci_str.length() != 4 && uci_str.length() != 5)
            throw std::invalid_argument("Invalid UCI move: " + uci_str);

        const Square from = string_to_square(uci_str.substr(0, 2));
        const Square to = string_to_square(uci_str.substr(2, 2));
        if (uci_str.length() == 4) return Move(from, to);

        switch (uci_str[4]) {
            case 'n': return Move(from, to, MoveFlag::PROMOTION, PieceType::KNIGHT);
            case 'b': return Move(from, to, MoveFlag::PROMOTION, PieceType::BISHOP);
            case 'r': return Move(from, to, MoveFlag::PROMOTION, PieceType::ROOK);
            case 'q': return Move(from, to, MoveFlag::PROMOTION, PieceType::QUEEN);
            default: throw std::invalid_argument("Invalid UCI move: " + uci_str);
        }
    }

}  // namespace chess
