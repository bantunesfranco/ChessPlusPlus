#include <algorithm>
#include <cassert>
#include <cctype>
#include <iostream>
#include <sstream>
#include <string>
#include <type_traits>

#include "chess/Board.hpp"
#include "chess/Eval.hpp"

using namespace chess;

namespace {

const Evaluator evaluator;

Board load(const std::string& fen) {
    Board board;
    board.load_fen(fen);
    return board;
}

/// Score for White of a position given as its board and castling fields
Score white_score(const std::string& position) {
    return evaluator.evaluate_white(load(position + " - 0 1"));
}

/// Check that White prefers the first position. The two should differ in one feature.
void prefers(const std::string& better, const std::string& worse, const std::string& reason) {
    const Score a = white_score(better), b = white_score(worse);
    std::cout << reason << ": " << a << " > " << b << std::endl;
    assert(a > b);
}

/// The same position with the colours swapped and the board turned around
std::string mirror(const std::string& fen) {
    std::istringstream fields(fen);
    std::string board, side, castling, rest;
    fields >> board >> side >> castling;
    std::getline(fields, rest);

    const auto swap_case = [](std::string s) {
        for (char& c : s) c = (char)(std::isupper((unsigned char)c) ? std::tolower(c) : std::toupper(c));
        return s;
    };
    std::string mirrored, rank;
    std::istringstream ranks(swap_case(board));
    while (std::getline(ranks, rank, '/')) mirrored = rank + (mirrored.empty() ? "" : "/" + mirrored);
    if (castling != "-") {
        castling = swap_case(castling);
        std::ranges::sort(castling);  // capitals first, as FEN wants
    }
    return mirrored + (side == "w" ? " b " : " w ") + castling + rest;
}

void test_perspective() {
    static_assert(std::is_nothrow_move_constructible_v<Evaluator>);

    Board board;
    assert(evaluator.evaluate(board) == 0);
    assert(evaluator.material_count(board) == 0);
    assert(evaluator.get_phase(board) == 1.0);

    // After 1.e4 material is equal; White's pawn is better placed
    board.load_fen("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1");
    assert(evaluator.material_count(board) == 0);
    assert(evaluator.evaluate_white(board) > 0);
    assert(evaluator.evaluate(board) == -evaluator.evaluate_white(board));

    // White up a pawn, with either side to move
    board.load_fen("rnbqkbnr/pppp1ppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    const Score score = evaluator.evaluate(board);
    assert(evaluator.material_count(board) == 100);
    assert(score > 50 && score < 200);
    assert(evaluator.evaluate_white(board) == score);
    board.load_fen("rnbqkbnr/pppp1ppp/8/8/8/8/PPPPPPPP/RNBQKBNR b KQkq - 0 1");
    assert(evaluator.material_count(board) == -100);
    assert(evaluator.evaluate(board) == -score);
    assert(evaluator.evaluate_white(board) == score);

    // White up a rook
    board.load_fen("rnbqkbn1/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQq - 0 1");
    assert(evaluator.material_count(board) == 500);

    // Material alone never looks like a forced mate
    board.load_fen("k7/8/QQ5Q/QQQQQQQQ/QQQQQQQQ/QQQQQQQQ/QQQQQQQQ/QQQQQQQK b - - 0 1");
    assert(evaluator.evaluate(board) < -10000 && !is_mate(evaluator.evaluate(board)));

    // Bare kings are a pure endgame
    board.load_fen("4k3/8/8/8/8/8/8/4K3 w - - 0 1");
    assert(evaluator.get_phase(board) == 0.0);

    // An evaluator keeps its own copy of the tables
    const Evaluator from_temporary{PieceSquareTables{}};
    board.reset();
    assert(from_temporary.evaluate(board) == 0);
}

void test_symmetry() {
    // No term may depend on the colour. Any mistake in turning the board shows here.
    for (const std::string fen : {
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
        "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
        "2q1rr1k/3bbnnp/p2p1pp1/2pPp3/PpP1P1P1/1P2BNNP/2BQ1PRK/7R b - - 0 1",
        "2r3k1/pppR1pp1/4p3/4P1P1/5P2/1P4K1/P1P5/8 w - - 0 1",
        "4b3/p3kp2/6p1/3pP2p/2pP1P2/4K1P1/P3N2P/8 w - - 0 1",
        "3rn2k/ppb2rpp/2ppqp2/5N2/2P1P3/1P5Q/PB3PPP/3RR1K1 w - - 0 1"}) {
        assert(evaluator.evaluate(load(fen)) == evaluator.evaluate(load(mirror(fen))));
    }
}

void test_pawns() {
    prefers("4k3/p7/8/4P3/8/8/8/4K3 w -", "4k3/3p4/8/4P3/8/8/8/4K3 w -", "Passed pawn over one held by a pawn");
    prefers("4k3/8/4P3/8/8/8/8/4K3 w -", "4k3/8/8/8/4P3/8/8/4K3 w -", "Passed pawn closer to promotion");
    prefers("4k3/pppp4/8/8/8/8/3PP3/4K3 w -", "4k3/pppp4/8/8/8/8/2P1P3/4K3 w -", "Connected pawns over isolated pawns");
    prefers("4k3/ppp5/8/8/8/8/PPP5/4K3 w -", "4k3/ppp5/8/8/8/P7/P1P5/4K3 w -", "Healthy pawns over doubled pawns");
}

void test_pieces() {
    prefers("4k3/pp6/8/8/8/8/PP6/2B1KB2 w -", "4k3/pp6/8/8/8/8/PP6/2B1KN2 w -", "Bishop pair over bishop and knight");
    prefers("4k3/p7/8/8/8/8/P7/3RK3 w -", "4k3/p7/8/8/8/3P4/8/3RK3 w -", "Rook on an open file");
    // The same bishop, free or shut in by its own pawns
    prefers("4k3/pp6/8/8/8/8/P6P/2B1K3 w -", "4k3/pp6/8/8/8/8/1P1P4/2B1K3 w -", "Mobile bishop over a trapped one");
}

void test_kings() {
    // With the pieces on, the king belongs behind its pawns
    prefers("r1bq1rk1/pppp1ppp/2n2n2/4p3/4P3/2N2N2/PPPP1PPP/R1BQ1RK1 w -",
            "r1bq1rk1/pppp1ppp/2n2n2/4p3/4P3/2N1KN2/PPPP1PPP/R1BQ1R2 w -", "Castled king over a king in the centre");
    // and in the endgame it should help
    prefers("4k3/p7/8/8/3K4/8/P7/8 w -", "4k3/p7/8/8/8/8/P7/K7 w -", "Active king in the endgame");
}

}  // namespace

int main() {
    test_perspective();
    test_symmetry();
    test_pawns();
    test_pieces();
    test_kings();
    std::cout << "Evaluation tests passed" << std::endl;
    return 0;
}
