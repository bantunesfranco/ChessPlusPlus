// Bratko-Kopec test: 24 positions with known best moves, from "A Test for Comparison
// of Human and Computer Performance in Chess" (Bratko and Kopec, 1982).
// https://www.chessprogramming.org/Bratko-Kopec_Test
#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "chess.hpp"

using namespace chess;

namespace {

struct TestPosition {
    std::string epd;                      // FEN without the two move counters
    std::vector<std::string> best_moves;  // UCI; any of them solves the position
};

const std::vector<TestPosition> POSITIONS = {
    {"1k1r4/pp1b1R2/3q2pp/4p3/2B5/4Q3/PPP2B2/2K5 b - -", {"d6d1"}},  // BK.01 Qd1+
    {"3r1k2/4npp1/1ppr3p/p6P/P2PPPP1/1NR5/5K2/2R5 w - -", {"d4d5"}},  // BK.02 d5
    {"2q1rr1k/3bbnnp/p2p1pp1/2pPp3/PpP1P1P1/1P2BNNP/2BQ1PRK/7R b - -", {"f6f5"}},  // BK.03 f5
    {"rnbqkb1r/p3pppp/1p6/2ppP3/3N4/2P5/PPP1QPPP/R1B1KB1R w KQkq -", {"e5e6"}},  // BK.04 e6
    {"r1b2rk1/2q1b1pp/p2ppn2/1p6/3QP3/1BN1B3/PPP3PP/R4RK1 w - -", {"c3d5", "a2a4"}},  // BK.05 Nd5 a4
    {"2r3k1/pppR1pp1/4p3/4P1P1/5P2/1P4K1/P1P5/8 w - -", {"g5g6"}},  // BK.06 g6
    {"1nk1r1r1/pp2n1pp/4p3/q2pPp1N/b1pP1P2/B1P2R2/2P1B1PP/R2Q2K1 w - -", {"h5f6"}},  // BK.07 Nf6
    {"4b3/p3kp2/6p1/3pP2p/2pP1P2/4K1P1/P3N2P/8 w - -", {"f4f5"}},  // BK.08 f5
    {"2kr1bnr/pbpq4/2n1pp2/3p3p/3P1P1B/2N2N1Q/PPP3PP/2KR1B1R w - -", {"f4f5"}},  // BK.09 f5
    {"3rr1k1/pp3pp1/1qn2np1/8/3p4/PP1R1P2/2P1NQPP/R1B3K1 b - -", {"c6e5"}},  // BK.10 Ne5
    {"2r1nrk1/p2q1ppp/bp1p4/n1pPp3/P1P1P3/2PBB1N1/4QPPP/R4RK1 w - -", {"f2f4"}},  // BK.11 f4
    {"r3r1k1/ppqb1ppp/8/4p1NQ/8/2P5/PP3PPP/R3R1K1 b - -", {"d7f5"}},  // BK.12 Bf5
    {"r2q1rk1/4bppp/p2p4/2pP4/3pP3/3Q4/PP1B1PPP/R3R1K1 w - -", {"b2b4"}},  // BK.13 b4
    {"rnb2r1k/pp2p2p/2pp2p1/q2P1p2/8/1Pb2NP1/PB2PPBP/R2Q1RK1 w - -", {"d1d2", "d1e1"}},  // BK.14 Qd2 Qe1
    {"2r3k1/1p2q1pp/2b1pr2/p1pp4/6Q1/1P1PP1R1/P1PN2PP/5RK1 w - -", {"g4g7"}},  // BK.15 Qxg7+
    {"r1bqkb1r/4npp1/p1p4p/1p1pP1B1/8/1B6/PPPN1PPP/R2Q1RK1 w kq -", {"d2e4"}},  // BK.16 Ne4
    {"r2q1rk1/1ppnbppp/p2p1nb1/3Pp3/2P1P1P1/2N2N1P/PPB1QP2/R1B2RK1 b - -", {"h7h5"}},  // BK.17 h5
    {"r1bq1rk1/pp2ppbp/2np2p1/2n5/P3PP2/N1P2N2/1PB3PP/R1B1QRK1 b - -", {"c5b3"}},  // BK.18 Nb3
    {"3rr3/2pq2pk/p2p1pnp/8/2QBPP2/1P6/P5PP/4RRK1 b - -", {"e8e4"}},  // BK.19 Rxe4
    {"r4k2/pb2bp1r/1p1qp2p/3pNp2/3P1P2/2N3P1/PPP1Q2P/2KRR3 w - -", {"g3g4"}},  // BK.20 g4
    {"3rn2k/ppb2rpp/2ppqp2/5N2/2P1P3/1P5Q/PB3PPP/3RR1K1 w - -", {"f5h6"}},  // BK.21 Nh6
    {"2r2rk1/1bqnbpp1/1p1ppn1p/pP6/N1P1P3/P2B1N1P/1B2QPP1/R2R2K1 b - -", {"b7e4"}},  // BK.22 Bxe4
    {"r1bqk2r/pp2bppp/2p5/3pP3/P2Q1P2/2N1B3/1PP3PP/R4RK1 b kq -", {"f7f6"}},  // BK.23 f6
    {"r2qnrnk/p2b2b1/1p1p2pp/2pPpp2/1PP1P3/PRNBB3/3QNPPP/5RK1 w - -", {"f2f4"}},  // BK.24 f4
};

// The depth is fixed, not the time, so that the result does not depend on the speed
// of the machine. This is no measure of full strength: with more time the engine
// solves more. Raise MIN_SOLVED when the engine improves. When a change makes the same
// depth much cheaper, raise DEPTH to one that takes about as long as before.
constexpr int DEPTH = 10;
constexpr int MIN_SOLVED = 12;

Board load(const TestPosition& position) {
    Board board;
    board.load_fen(position.epd + " 0 1");
    return board;
}

void test_positions() {
    assert(POSITIONS.size() == 24);
    for (const TestPosition& position : POSITIONS) {
        const Board board = load(position);
        assert(board.to_fen() == position.epd + " 0 1");
        assert(board.is_valid_position());
        assert(!board.is_game_over());
        for (const std::string& move : position.best_moves)
            assert(board.is_legal_move(Move::from_uci(move)));
    }
}

void test_solves() {
    std::vector<std::string> found(POSITIONS.size());
    std::atomic<size_t> next = 0;
    const auto work = [&] {
        for (size_t i; (i = next++) < POSITIONS.size();) {
            Engine engine;
            found[i] = engine.find_best_move(load(POSITIONS[i]), {.depth = DEPTH}).best_move->to_uci();
        }
    };
    {
        std::array<std::jthread, 4> workers;  // joined at the end of this block
        for (std::jthread& worker : workers) worker = std::jthread(work);
    }

    int solved = 0;
    for (size_t i = 0; i < POSITIONS.size(); ++i) {
        const std::vector<std::string>& best = POSITIONS[i].best_moves;
        const bool ok = std::ranges::find(best, found[i]) != best.end();
        solved += ok;
        std::cout << "BK." << (i < 9 ? "0" : "") << i + 1 << ": " << found[i]
                  << (ok ? " solved" : ", expected " + best[0]) << std::endl;
    }
    std::cout << "Solved " << solved << " of " << POSITIONS.size() << " at depth " << DEPTH << std::endl;
    assert(solved >= MIN_SOLVED);
}

}  // namespace

int main() {
    test_positions();
    test_solves();
    std::cout << "Bratko-Kopec tests passed" << std::endl;
    return 0;
}
