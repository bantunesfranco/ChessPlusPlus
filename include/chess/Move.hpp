#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>

#include "types.hpp"

namespace chess {

    class Move {
    private:
        uint32_t data = 0;  // Packed move data

        /// Is the flag among these? One bit for each, tested all at once.
        [[nodiscard]] bool is_one_of(const unsigned flags) const { return flags >> (int)flag() & 1; }

    public:
        Move() = default;

        /// Board works out the flag itself, so Move(from, to) is enough to play a
        /// move, including castling and en passant. A promotion needs its piece.
        /// @throws std::invalid_argument if a square is Square::INVALID
        Move(Square from, Square to, MoveFlag flag = MoveFlag::NORMAL,
             PieceType promotion = PieceType::NONE) {
            if (from >= Square::INVALID || to >= Square::INVALID)
                throw std::invalid_argument("Move needs two valid squares");
            data = (static_cast<int>(from)) |
                   (static_cast<int>(to) << 6) |
                   (static_cast<int>(flag) << 12) |
                   (static_cast<int>(promotion) << 15);
        }

        // Accessors
        [[nodiscard]] Square from() const { return Square(data & 0x3F); }
        [[nodiscard]] Square to() const { return Square((data >> 6) & 0x3F); }
        [[nodiscard]] MoveFlag flag() const { return MoveFlag((data >> 12) & 0x7); }
        [[nodiscard]] PieceType promotion() const { return PieceType((data >> 15) & 0x7); }

        // Query methods
        [[nodiscard]] bool is_capture() const {
            return is_one_of(1U << (int)MoveFlag::CAPTURE | 1U << (int)MoveFlag::CAPTURE_PROMOTION |
                             1U << (int)MoveFlag::EN_PASSANT);
        }
        [[nodiscard]] bool is_promotion() const {
            return is_one_of(1U << (int)MoveFlag::PROMOTION | 1U << (int)MoveFlag::CAPTURE_PROMOTION);
        }
        [[nodiscard]] bool is_castling() const { return flag() == MoveFlag::CASTLING; }
        [[nodiscard]] bool is_en_passant() const { return flag() == MoveFlag::EN_PASSANT; }

        // Comparison (includes the flag)
        bool operator==(const Move& other) const { return data == other.data; }
        bool operator!=(const Move& other) const { return data != other.data; }

        /// UCI notation, such as "e2e4" or "e7e8q"
        [[nodiscard]] std::string to_uci() const;

        /// Parse UCI notation. The text does not say whether a move is a capture,
        /// so the flag is only ever NORMAL or PROMOTION.
        /// @throws std::invalid_argument if the text is malformed
        [[nodiscard]] static Move from_uci(const std::string& uci_str);

        [[nodiscard]] uint32_t raw() const { return data; }
    };

    // Move list for generator
    class MoveList {
    private:
        // In a union, so that a new list is not filled with moves that nobody reads
        union {
            std::array<Move, 256> moves;
        };
        size_t count = 0;

    public:
        MoveList() {}

        void add(const Move m) { moves[count++] = m; }
        void clear() { count = 0; }

        [[nodiscard]] size_t size() const { return count; }
        [[nodiscard]] bool empty() const { return count == 0; }

        Move operator[](const size_t idx) const { return moves[idx]; }
        [[nodiscard]] Move at(const size_t idx) const {
            if (idx >= count) throw std::out_of_range("MoveList index out of range");
            return moves[idx];
        }

        // Iterator support
        auto begin() { return moves.begin(); }
        auto end() { return moves.begin() + count; }
        [[nodiscard]] auto begin() const { return moves.begin(); }
        [[nodiscard]] auto end() const { return moves.begin() + count; }
    };
}  // namespace chess
