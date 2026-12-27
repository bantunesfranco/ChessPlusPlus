#include <cassert>
#include <iostream>
#include <stdexcept>

#include "Game.hpp"

using namespace chess;

namespace {

std::string san(const std::string& fen, const std::string& uci) {
    Board board;
    board.load_fen(fen);
    const std::string text = to_san(board, Move::from_uci(uci));
    std::cout << uci << " is " << text << std::endl;
    return text;
}

void test_notation() {
    const std::string start = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
    assert(san(start, "e2e4") == "e4");
    assert(san(start, "g1f3") == "Nf3");
    assert(san("rnbqkbnr/ppp1pppp/8/3p4/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2", "e4d5") == "exd5");
    assert(san("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1", "e5d6") == "exd6");
    assert(san("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1", "e1g1") == "O-O");
    assert(san("r3k2r/8/8/8/8/8/8/R3K2R b KQkq - 0 1", "e8c8") == "O-O-O");
    assert(san("3rk3/4P3/8/8/8/8/8/4K3 w - - 0 1", "e7d8q") == "exd8=Q+");
    assert(san("6k1/5ppp/8/8/8/8/8/R3K3 w - - 0 1", "a1a8") == "Ra8#");

    // Two pieces that can reach the square: tell them apart by file, rank or both
    assert(san("4k3/8/8/8/8/8/8/R4RK1 w - - 0 1", "a1d1") == "Rad1");
    assert(san("4k3/8/8/R7/8/8/8/R5K1 w - - 0 1", "a1a3") == "R1a3");
    assert(san("8/2k5/8/8/4Q2Q/8/8/K6Q w - - 0 1", "h4e1") == "Qh4e1");
    // The other knight is pinned, so there is nothing to tell apart
    assert(san("4k3/4r3/8/8/8/8/4N3/N3K3 w - - 0 1", "a1c2") == "Nc2");

    assert(line_to_san(Board(), {"e2e4", "e7e5", "g1f3"}) == "e4 e5 Nf3");
    assert(line_to_san(Board(), {"e2e4", "e2e4", "g1f3"}) == "e4");
    assert(line_to_san(Board(), {"nonsense"}).empty());
}

void test_moves_between_squares() {
    const auto between = [](const std::string& fen, const Square from, const Square to) {
        Board board;
        board.load_fen(fen);
        std::string found;
        for (const Move move : moves_between(board, from, to)) found += (found.empty() ? "" : " ") + move.to_uci();
        return found;
    };
    const std::string castling = "r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1";
    assert(between(castling, Square::E1, Square::E2) == "e1e2");
    assert(between(castling, Square::E1, Square::E4).empty());
    assert(between("k7/4P3/8/8/8/8/8/7K w - - 0 1", Square::E7, Square::E8) == "e7e8q e7e8r e7e8b e7e8n");

    // Castling by moving the king two squares or onto the rook
    assert(between(castling, Square::E1, Square::G1) == "e1g1");
    assert(between(castling, Square::E1, Square::H1) == "e1g1");
    assert(between(castling, Square::E1, Square::A1) == "e1c1");
    const std::string black = "r3k2r/8/8/8/8/8/8/R3K2R b KQkq - 0 1";
    assert(between(black, Square::E8, Square::H8) == "e8g8" && between(black, Square::E8, Square::A8) == "e8c8");

    // but only if castling is legal
    assert(between("r3k2r/8/8/8/8/8/8/R3K2R w - - 0 1", Square::E1, Square::H1).empty());
    assert(between("4kr2/8/8/8/8/8/8/R3K2R w KQ - 0 1", Square::E1, Square::H1).empty());  // f1 is attacked
    assert(between("4k3/8/8/8/8/8/8/RN2K2R w KQ - 0 1", Square::E1, Square::A1).empty());  // b1 is taken
    // and moving the rook to the king is an ordinary, illegal rook move
    assert(between(castling, Square::H1, Square::E1).empty());
}

void test_playing() {
    Game game;
    game.append(Move::from_uci("e2e4"), 25);
    game.append(Move::from_uci("e7e5"));
    assert(game.last_ply() == 2 && game.at_end());
    assert(game.moves()[0].san == "e4" && game.moves()[0].white_score == 25 && !game.moves()[1].white_score);
    assert(game.uci_position().ends_with(" moves e2e4 e7e5"));

    assert(game.at(0).to_fen() == Board().to_fen() && game.at(1).side_to_move() == Color::BLACK);

    // An engine's move does not pull the view away from an earlier position
    game.view(1);
    game.append(Move::from_uci("g1f3"));
    assert(game.viewed_ply() == 1 && game.last_ply() == 3);
    assert(game.viewed().side_to_move() == Color::BLACK);

    // A move from an earlier position replaces what came after it
    game.play_from_view(Move::from_uci("c7c5"));
    assert(game.last_ply() == 2 && game.at_end() && game.moves()[1].san == "c5");

    game.view(-5);
    assert(game.viewed_ply() == 0);
    game.view(100);
    assert(game.at_end());

    // An illegal move changes nothing
    bool thrown = false;
    game.view(0);
    try { game.play_from_view(Move::from_uci("e2e5")); } catch (const std::invalid_argument&) { thrown = true; }
    assert(thrown && game.last_ply() == 2);
}

void test_undo() {
    Game game;
    for (const char* move : {"e2e4", "e7e5", "g1f3"}) game.append(Move::from_uci(move));
    game.undo(2);
    assert(game.last_ply() == 1 && game.at_end() && game.latest().side_to_move() == Color::BLACK);
    game.undo(5);
    assert(game.last_ply() == 0 && game.latest().to_fen() == Board().to_fen());
    game.undo(1);  // nothing left
}

void test_positions_and_results() {
    Game game;
    assert(game.result().empty());
    for (const char* move : {"f2f3", "e7e5", "g2g4", "d8h4"}) game.append(Move::from_uci(move));
    assert(game.result() == "Checkmate, Black wins");
    assert(game.moves().back().san == "Qh4#");

    bool thrown = false;
    try { game.load_fen("nonsense"); } catch (const std::invalid_argument&) { thrown = true; }
    assert(thrown && game.last_ply() == 4);

    game.load_fen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1");
    assert(game.last_ply() == 0 && game.result() == "Draw by stalemate");
    game.load_fen("4k3/8/8/8/8/8/8/4K3 w - - 0 1");
    assert(game.result() == "Draw by insufficient material");
    game.load_fen("4k3/8/8/8/8/8/8/R3K3 w - - 100 80");
    assert(game.result() == "Draw by the 50-move rule");

    // Repetitions count positions from the whole game
    game.new_game();
    for (int i = 0; i < 2; ++i)
        for (const char* move : {"g1f3", "g8f6", "f3g1", "f6g8"}) game.append(Move::from_uci(move));
    assert(game.result() == "Draw by repetition");
}

}  // namespace

int main() {
    test_notation();
    test_moves_between_squares();
    test_playing();
    test_undo();
    test_positions_and_results();
    std::cout << "Game tests passed" << std::endl;
    return 0;
}
