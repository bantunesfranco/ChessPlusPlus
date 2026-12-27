#include "chess/types.hpp"

#include <stdexcept>

namespace chess {

    Square string_to_square(const std::string& s) {
        if (s == "-") return Square::INVALID;
        if (s.length() != 2) throw std::invalid_argument("Invalid square");

        const int file = s[0] - 'a';  // 0-7
        const int rank = s[1] - '1';  // 0-7

        if (file < 0 || file > 7 || rank < 0 || rank > 7)
            throw std::invalid_argument("Invalid square");

        return make_square(file, rank);
    }

    std::string square_to_string(const Square sq) {
        if (sq == Square::INVALID) return "-";
        return {(char)('a' + square_file(sq)), (char)('1' + square_rank(sq))};
    }

    char piece_to_char(const Piece p) {
        return "PNBRQKpnbrqk."[(int)p];
    }

}  // namespace chess
