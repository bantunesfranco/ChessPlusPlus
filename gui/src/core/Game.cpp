#include "Game.hpp"

#include <algorithm>
#include <stdexcept>

using namespace chess;

namespace {

/// The legal move with these squares and promotion, which also has the right flags
Move find_legal(const Board& board, const Move wanted) {
    MoveList moves;
    board.generate_moves(moves);
    for (const Move move : moves)
        if (move.from() == wanted.from() && move.to() == wanted.to() && move.promotion() == wanted.promotion())
            return move;
    throw std::invalid_argument("Illegal move: " + wanted.to_uci());
}

std::string piece_letter(const PieceType type) {
    return std::string(1, piece_to_char(make_piece(Color::WHITE, type)));
}

/// What has to be added to tell this piece apart from others that can go to the same square
std::string disambiguation(const Board& board, const Move move) {
    const Piece piece = board.piece_at(move.from());
    bool needed = false, same_file = false, same_rank = false;
    MoveList moves;
    board.generate_moves(moves);
    for (const Move other : moves) {
        if (other.to() != move.to() || other.from() == move.from() || board.piece_at(other.from()) != piece) continue;
        needed = true;
        same_file |= square_file(other.from()) == square_file(move.from());
        same_rank |= square_rank(other.from()) == square_rank(move.from());
    }
    const std::string square = square_to_string(move.from());
    if (!needed) return "";
    if (!same_file) return square.substr(0, 1);
    return same_rank ? square : square.substr(1);
}

}  // namespace

std::string to_san(const Board& board, const Move wanted) {
    const Move move = find_legal(board, wanted);
    const PieceType type = get_piece_type(board.piece_at(move.from()));

    std::string san;
    if (move.is_castling()) {
        san = square_file(move.to()) == 6 ? "O-O" : "O-O-O";
    } else {
        if (type != PieceType::PAWN) san = piece_letter(type) + disambiguation(board, move);
        else if (move.is_capture()) san = square_to_string(move.from()).substr(0, 1);
        if (move.is_capture()) san += 'x';
        san += square_to_string(move.to());
        if (move.is_promotion()) san += '=' + piece_letter(move.promotion());
    }

    Board next = board;
    next.make_move(move);
    if (next.is_in_check()) san += next.is_checkmate() ? '#' : '+';
    return san;
}

std::string line_to_san(Board board, const std::vector<std::string>& uci_moves) {
    std::string line;
    try {
        for (const std::string& text : uci_moves) {
            const Move move = Move::from_uci(text);
            const std::string san = to_san(board, move);
            board.make_move(move);
            line += (line.empty() ? "" : " ") + san;
        }
    } catch (const std::invalid_argument&) {
        // The line belongs to another position or is broken: show what made sense
    }
    return line;
}

std::vector<Move> moves_between(const Board& board, const Square from, const Square to) {
    MoveList legal;
    board.generate_moves(legal);
    std::vector<Move> found;
    for (const Move move : legal) {
        if (move.from() != from) continue;
        // Castling is stored as a king move to the g or c file; the rook is on the h or a file
        const bool onto_rook = move.is_castling() && square_rank(to) == square_rank(from) &&
                               square_file(to) == (square_file(move.to()) == 6 ? 7 : 0);
        if (move.to() == to || onto_rook) found.push_back(move);
    }
    return found;
}

void Game::new_game() {
    positions.assign(1, Board());
    entries.clear();
    viewed_index = 0;
}

void Game::load_fen(const std::string& fen) {
    Board board;
    board.load_fen(fen);  // throws before anything changes
    positions.assign(1, board);
    entries.clear();
    viewed_index = 0;
}

void Game::append(const Move move, const std::optional<Score> white_score) {
    const bool follow = at_end();
    const Move legal = find_legal(latest(), move);
    std::string san = to_san(latest(), legal);

    Board next = latest();
    next.make_move(legal);
    positions.push_back(std::move(next));
    entries.push_back({legal, std::move(san), white_score});
    if (follow) viewed_index = last_ply();
}

void Game::play_from_view(const Move move) {
    (void)find_legal(viewed(), move);  // throws before anything is dropped
    undo(last_ply() - viewed_ply());
    append(move);
}

void Game::undo(const int plies) {
    const int remaining = std::max(last_ply() - plies, 0);
    positions.resize(remaining + 1);
    entries.resize(remaining);
    viewed_index = remaining;
}

void Game::view(const int ply) {
    viewed_index = std::clamp(ply, 0, last_ply());
}

std::string Game::uci_position() const {
    std::string command = "position fen " + start().to_fen();
    if (!entries.empty()) command += " moves";
    for (const Entry& entry : entries) command += " " + entry.move.to_uci();
    return command;
}

std::string Game::result() const {
    const Board& board = latest();
    if (board.is_checkmate())
        return std::string("Checkmate, ") + (board.side_to_move() == Color::WHITE ? "Black" : "White") + " wins";
    if (board.is_stalemate()) return "Draw by stalemate";
    if (board.is_insufficient_material()) return "Draw by insufficient material";
    if (board.is_threefold_repetition()) return "Draw by repetition";
    if (board.is_50_move_draw()) return "Draw by the 50-move rule";
    return "";
}
