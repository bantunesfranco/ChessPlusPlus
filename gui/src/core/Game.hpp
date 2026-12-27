#pragma once

#include <optional>
#include <string>
#include <vector>

#include "chess.hpp"

/// Standard notation, such as "Nf3" or "exd8=Q+". The move must be legal.
std::string to_san(const chess::Board& board, chess::Move move);

/// A line of UCI moves in standard notation, up to the first one that is not legal
std::string line_to_san(chess::Board board, const std::vector<std::string>& uci_moves);

/// The legal moves a player can mean by moving a piece from one square to another: none,
/// one, or four for a promotion. Moving the king onto its rook also means castling.
std::vector<chess::Move> moves_between(const chess::Board& board, chess::Square from, chess::Square to);

/// A game as the window shows it: all positions so far, one of which is being viewed.
/// A ply is one move by one side; ply 0 is the position before the first move.
class Game {
public:
    struct Entry {
        chess::Move move;
        std::string san;
        std::optional<chess::Score> white_score;  // what an engine thought, seen from White
    };

    void new_game();

    /// Start from a position. Throws std::invalid_argument, changing nothing, if it is not valid.
    void load_fen(const std::string& fen);

    /// Play at the end of the game. The view follows only if it was at the end.
    void append(chess::Move move, std::optional<chess::Score> white_score = std::nullopt);

    /// Play from the position being viewed, which drops any moves after it
    void play_from_view(chess::Move move);

    void undo(int plies);

    void view(int ply);
    [[nodiscard]] int viewed_ply() const { return viewed_index; }
    [[nodiscard]] int last_ply() const { return (int)entries.size(); }
    [[nodiscard]] bool at_end() const { return viewed_ply() == last_ply(); }

    [[nodiscard]] const chess::Board& viewed() const { return positions[viewed_index]; }
    [[nodiscard]] const chess::Board& latest() const { return positions.back(); }
    [[nodiscard]] const std::vector<Entry>& moves() const { return entries; }

    /// The position after this many moves, which must not be more than last_ply()
    [[nodiscard]] const chess::Board& at(int ply) const { return positions.at(ply); }

    /// Number and side of the first move, which differ if the game started from a FEN
    [[nodiscard]] const chess::Board& start() const { return positions.front(); }

    /// UCI command that describes the latest position
    [[nodiscard]] std::string uci_position() const;

    /// Such as "Checkmate, White wins", or empty while the game goes on
    [[nodiscard]] std::string result() const;

private:
    std::vector<chess::Board> positions{chess::Board()};  // one more than there are moves
    std::vector<Entry> entries;
    int viewed_index = 0;
};
