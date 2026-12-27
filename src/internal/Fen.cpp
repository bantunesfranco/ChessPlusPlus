#include "internal/Fen.hpp"

#include <charconv>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace chess::internal {

    namespace {

        constexpr std::string_view PIECE_CHARS = "PNBRQKpnbrqk";  // in Piece order
        constexpr std::string_view CASTLE_CHARS = "KQkq";         // in castling bit order
        constexpr Bitboard BACK_RANKS = 0xFF000000000000FFULL;

        [[noreturn]] void fail(const std::string& reason) {
            throw std::invalid_argument("Invalid FEN: " + reason);
        }

        void parse_board(const std::string_view text, Position& pos) {
            int file = 0, rank = 7;
            for (const char c : text) {
                if (c == '/') {
                    if (file != 8 || rank == 0) fail("board needs 8 ranks of 8 squares");
                    file = 0;
                    --rank;
                } else if (c >= '1' && c <= '8') {
                    file += c - '0';
                } else {
                    const size_t piece = PIECE_CHARS.find(c);
                    if (piece == std::string_view::npos) fail(std::string("unknown piece '") + c + "'");
                    if (file >= 8) fail("board needs 8 ranks of 8 squares");
                    put_piece(pos, (Piece)piece, make_square(file, rank));
                    ++file;
                }
                if (file > 8) fail("board needs 8 ranks of 8 squares");
            }
            if (file != 8 || rank != 0) fail("board needs 8 ranks of 8 squares");

            for (const Color color : {Color::WHITE, Color::BLACK}) {
                const auto& pieces = pos.pieces[(int)color];
                if (popcount(pieces[(int)PieceType::KING]) != 1) fail("each side needs exactly one king");
                if (pieces[(int)PieceType::PAWN] & BACK_RANKS) fail("pawn on the first or last rank");
            }
        }

        void parse_castling(const std::string_view text, Position& pos) {
            if (text == "-") return;
            constexpr Square rooks[] = {Square::H1, Square::A1, Square::H8, Square::A8};
            for (const char c : text) {
                const size_t i = CASTLE_CHARS.find(c);
                if (i == std::string_view::npos) fail("bad castling rights");
                const Color color = i < 2 ? Color::WHITE : Color::BLACK;
                const Square king = color == Color::WHITE ? Square::E1 : Square::E8;
                if (piece_at(pos, king) != make_piece(color, PieceType::KING) ||
                    piece_at(pos, rooks[i]) != make_piece(color, PieceType::ROOK))
                    fail("castling right without the king and rook in place");
                pos.castle_rights |= 1 << i;
            }
        }

        void parse_en_passant(const std::string& text, Position& pos) {
            const Square target = string_to_square(text);
            if (target == Square::INVALID) return;

            // The pawn just moved from behind the target square to in front of it
            const bool white_moved = pos.side_to_move == Color::BLACK;
            const int forward = white_moved ? 8 : -8;
            if (square_rank(target) != (white_moved ? 2 : 5) ||
                piece_at(pos, target) != Piece::NONE ||
                piece_at(pos, (Square)((int)target - forward)) != Piece::NONE ||
                piece_at(pos, (Square)((int)target + forward)) != make_piece(opposite(pos.side_to_move), PieceType::PAWN))
                fail("en passant square does not follow a double pawn push");
            pos.en_passant_square = target;
        }

        template <typename Number>
        Number parse_number(const std::string& text, const Number min) {
            Number value{};
            const char* end = text.data() + text.size();
            if (const auto [ptr, ec] = std::from_chars(text.data(), end, value); ec != std::errc{} || ptr != end || value < min)
                fail("bad move counter '" + text + "'");
            return value;
        }

    }  // namespace

    Position parse_fen(const std::string& fen) {
        init_attacks();

        std::istringstream stream(fen);
        std::vector<std::string> fields;
        for (std::string field; stream >> field;) fields.push_back(field);
        if (fields.size() != 6) fail("expected 6 fields, got " + std::to_string(fields.size()));

        Position pos;
        parse_board(fields[0], pos);

        if (fields[1] == "w") pos.side_to_move = Color::WHITE;
        else if (fields[1] == "b") pos.side_to_move = Color::BLACK;
        else fail("side to move must be 'w' or 'b'");

        parse_castling(fields[2], pos);
        parse_en_passant(fields[3], pos);
        pos.halfmove_clock = parse_number<uint16_t>(fields[4], 0);
        pos.fullmove_number = parse_number<uint32_t>(fields[5], 1);

        if (is_in_check(pos, opposite(pos.side_to_move))) fail("the side that just moved is in check");

        pos.zobrist_hash ^= state_hash(pos);
        return pos;
    }

    std::string to_fen(const Position& pos) {
        std::string fen;
        for (int rank = 7; rank >= 0; --rank) {
            int empty = 0;
            for (int file = 0; file < 8; ++file) {
                const Piece piece = piece_at(pos, make_square(file, rank));
                if (piece == Piece::NONE) {
                    ++empty;
                    continue;
                }
                if (empty > 0) fen += std::to_string(empty);
                empty = 0;
                fen += piece_to_char(piece);
            }
            if (empty > 0) fen += std::to_string(empty);
            if (rank > 0) fen += '/';
        }

        fen += pos.side_to_move == Color::WHITE ? " w " : " b ";
        if (pos.castle_rights == 0) fen += '-';
        for (int i = 0; i < 4; ++i)
            if (pos.castle_rights & (1 << i)) fen += CASTLE_CHARS[i];
        fen += ' ' + square_to_string(pos.en_passant_square);
        fen += ' ' + std::to_string(pos.halfmove_clock);
        fen += ' ' + std::to_string(pos.fullmove_number);
        return fen;
    }

}  // namespace chess::internal
