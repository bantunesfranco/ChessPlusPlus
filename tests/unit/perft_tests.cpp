// Perft: counts the leaf nodes of the legal move tree and compares them with
// published values. Any error in move generation, make or undo changes a count.
#include <cassert>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

#include "chess/Board.hpp"

using namespace chess;

namespace {

struct PerftCase {
    std::string name;
    std::string fen;
    std::vector<uint64_t> expected;  // expected[i] = nodes at depth i + 1
};

// https://www.chessprogramming.org/Perft_Results
const std::vector<PerftCase> CASES = {
    {"start position", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", {20, 400, 8902}},
    {"kiwipete", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", {48, 2039, 97862}},
    {"en passant pins", "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", {14, 191, 2812, 43238}},
    {"promotions", "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", {6, 264, 9467}},
    {"promotion captures", "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", {44, 1486, 62379}},
    {"middlegame", "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10", {46, 2079, 89890}},
};

uint64_t perft(Board& board, const int depth) {
    MoveList moves;
    board.generate_moves(moves);
    if (depth == 1) return moves.size();

    uint64_t nodes = 0;
    for (const Move move : moves) {
        board.make_move(move);
        nodes += perft(board, depth - 1);
        board.undo_move();
    }
    return nodes;
}

// Every position reached by moves must equal the same position loaded from FEN,
// and undo must restore exactly what was there.
void check_state(Board& board, const int depth) {
    const std::string fen = board.to_fen();
    const Hash hash = board.zobrist_hash();

    Board loaded;
    loaded.load_fen(fen);
    assert(loaded.to_fen() == fen);
    assert(loaded.zobrist_hash() == hash);

    if (depth == 0) return;
    MoveList moves;
    board.generate_moves(moves);
    for (const Move move : moves) {
        board.make_move(move);
        check_state(board, depth - 1);
        board.undo_move();
        assert(board.to_fen() == fen);
        assert(board.zobrist_hash() == hash);
    }
}

}  // namespace

int main() {
    int failures = 0;
    for (const auto& [name, fen, expected] : CASES) {
        try {
            Board board;
            board.load_fen(fen);
            for (size_t i = 0; i < expected.size(); ++i) {
                const uint64_t nodes = perft(board, static_cast<int>(i) + 1);
                if (nodes == expected[i]) continue;
                std::cerr << "FAILED " << name << " depth " << i + 1 << ": got " << nodes
                          << ", expected " << expected[i] << std::endl;
                ++failures;
            }
        } catch (const std::exception& e) {
            std::cerr << "FAILED " << name << ": " << e.what() << std::endl;
            ++failures;
        }
    }
    if (failures > 0) return 1;

    for (const auto& test : CASES) {
        Board board;
        board.load_fen(test.fen);
        check_state(board, 2);
    }
    std::cout << "All perft counts match" << std::endl;
    return 0;
}
