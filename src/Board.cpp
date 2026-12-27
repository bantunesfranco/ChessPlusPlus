#include "chess/Board.hpp"

#include <algorithm>
#include <stdexcept>

#include "internal/BoardImpl.hpp"
#include "internal/Fen.hpp"

namespace chess {

    namespace {

        void append_squares(internal::Bitboard bb, std::vector<Square>& squares) {
            while (bb) squares.push_back((Square)internal::pop_lsb(bb));
        }

        /// Find the legal move with the same squares and promotion piece, which also
        /// has the right flag
        std::optional<Move> find_legal_move(const internal::Position& pos, const Move wanted) {
            MoveList moves;
            internal::generate_pseudo_legal_moves(pos, moves);
            for (const Move move : moves) {
                if (move.from() == wanted.from() && move.to() == wanted.to() && move.promotion() == wanted.promotion())
                    return internal::keeps_king_safe(pos, move) ? std::optional(move) : std::nullopt;
            }
            return std::nullopt;
        }

        bool has_legal_move(const internal::Position& pos) {
            MoveList moves;
            internal::generate_pseudo_legal_moves(pos, moves);
            return std::ranges::any_of(moves, [&](const Move move) { return internal::keeps_king_safe(pos, move); });
        }

    }  // namespace

    Board::Board() : impl(std::make_unique<Impl>()) {}

    Board::~Board() = default;

    Board::Board(const Board& board): impl(std::make_unique<Impl>(*board.impl)) {}

    Board& Board::operator=(const Board& other)
    {
        if (this != &other)
            impl = std::make_unique<Impl>(*other.impl);
        return *this;
    }

    Board::Board(Board&& other) noexcept = default;

    Board& Board::operator=(Board&& other) noexcept = default;

    // === Initialization ===

    void Board::load_fen(const std::string& fen) {
        impl->position = internal::parse_fen(fen);  // throws before anything changes
        impl->history.clear();
    }

    std::string Board::to_fen() const {
        return internal::to_fen(impl->position);
    }

    void Board::reset() {
        impl->position = internal::starting_position();
        impl->history.clear();
    }

    // === Board Queries ===

    Piece Board::piece_at(const Square sq) const {
        if (sq >= Square::INVALID) return Piece::NONE;
        return internal::piece_at(impl->position, sq);
    }

    std::vector<Square> Board::pieces_of_type(const Color color, const PieceType type) const {
        std::vector<Square> squares;
        if (type != PieceType::NONE)
            append_squares(impl->position.pieces[(int)color][(int)type], squares);
        return squares;
    }

    std::vector<Square> Board::pieces_of_color(const Color color) const {
        std::vector<Square> squares;
        for (const internal::Bitboard bb : impl->position.pieces[(int)color])
            append_squares(bb, squares);
        return squares;
    }

    Color Board::side_to_move() const {
        return impl->position.side_to_move;
    }

    bool Board::can_castle_kingside(const Color color) const {
        const uint8_t mask = color == Color::WHITE ? internal::WHITE_KINGSIDE : internal::BLACK_KINGSIDE;
        return (impl->position.castle_rights & mask) != 0;
    }

    bool Board::can_castle_queenside(const Color color) const {
        const uint8_t mask = color == Color::WHITE ? internal::WHITE_QUEENSIDE : internal::BLACK_QUEENSIDE;
        return (impl->position.castle_rights & mask) != 0;
    }

    Square Board::en_passant_square() const {
        return impl->position.en_passant_square;
    }

    int Board::halfmove_clock() const {
        return impl->position.halfmove_clock;
    }

    int Board::fullmove_number() const {
        return (int)impl->position.fullmove_number;
    }

    // === Move Handling ===

    void Board::generate_moves(MoveList& moves) const {
        internal::generate_legal_moves(impl->position, moves);
    }

    void Board::generate_captures(MoveList& moves) const {
        MoveList legal_moves;
        generate_moves(legal_moves);

        moves.clear();
        for (const Move move : legal_moves)
            if (move.is_capture()) moves.add(move);
    }

    bool Board::is_legal_move(const Move move) const {
        return find_legal_move(impl->position, move).has_value();
    }

    void Board::make_move(const Move move) {
        const std::optional<Move> legal = find_legal_move(impl->position, move);
        if (!legal) throw std::invalid_argument("Illegal move: " + move.to_uci());

        impl->history.push_back({*legal, impl->position});
        internal::apply_move(impl->position, *legal);
    }

    void Board::undo_move() {
        if (impl->history.empty())
            throw std::runtime_error("No moves to undo");
        impl->position = impl->history.back().before;
        impl->history.pop_back();
    }

    std::vector<Move> Board::move_history() const {
        std::vector<Move> moves;
        moves.reserve(impl->history.size());
        for (const auto& entry : impl->history) moves.push_back(entry.move);
        return moves;
    }

    void Board::clear_history() {
        impl->history.clear();
    }

    // === Game State Queries ===

    bool Board::is_in_check() const {
        return internal::is_in_check(impl->position, side_to_move());
    }

    bool Board::is_checkmate() const {
        return is_in_check() && !has_legal_move(impl->position);
    }

    bool Board::is_stalemate() const {
        return !is_in_check() && !has_legal_move(impl->position);
    }

    bool Board::is_50_move_draw() const {
        return impl->position.halfmove_clock >= 100;
    }

    int Board::position_repetitions() const {
        return (int)std::ranges::count_if(impl->history, [this](const Impl::HistoryEntry& entry) {
            return entry.before.zobrist_hash == impl->position.zobrist_hash;
        });
    }

    bool Board::is_threefold_repetition() const {
        return position_repetitions() >= 2;  // two earlier occurrences and this one
    }

    bool Board::is_game_over() const {
        return game_result().has_value();
    }

    std::optional<double> Board::game_result() const {
        if (!has_legal_move(impl->position)) {
            if (!is_in_check()) return 0.5;
            // If white is to move and in checkmate, black won
            return side_to_move() == Color::WHITE ? 0.0 : 1.0;
        }
        if (is_50_move_draw() || is_threefold_repetition()) return 0.5;
        return std::nullopt;
    }

    // === Display ===

    std::string Board::to_string() const {
        std::string ascii;
        for (int rank = 7; rank >= 0; --rank) {
            for (int file = 0; file < 8; ++file) {
                ascii += piece_to_char(piece_at(make_square(file, rank)));
                ascii += ' ';
            }
            ascii += std::to_string(rank + 1);
            ascii += '\n';
        }
        ascii += "a b c d e f g h";
        return ascii;
    }

    // === Advanced Queries ===

    Hash Board::zobrist_hash() const {
        return impl->position.zobrist_hash;
    }

    bool Board::is_valid_position() const {
        const internal::Position& pos = impl->position;
        for (const Color color : {Color::WHITE, Color::BLACK}) {
            const auto count = [&](const PieceType type) {
                return internal::popcount(pos.pieces[(int)color][(int)type]);
            };
            // Every piece beyond the starting set was once a pawn
            const int promoted = std::max(count(PieceType::KNIGHT) - 2, 0) + std::max(count(PieceType::BISHOP) - 2, 0)
                               + std::max(count(PieceType::ROOK) - 2, 0) + std::max(count(PieceType::QUEEN) - 1, 0);
            if (count(PieceType::PAWN) + promoted > 8) return false;
        }

        const auto king = (Square)internal::lsb(pos.pieces[(int)pos.side_to_move][(int)PieceType::KING]);
        return internal::popcount(internal::attackers(pos, king, opposite(pos.side_to_move))) <= 2;
    }

}  // namespace chess
