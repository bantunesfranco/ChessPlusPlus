#include <cassert>
#include <cstdlib>
#include <iostream>

#include "internal/CorrectionHistory.hpp"
#include "internal/Fen.hpp"

using namespace chess;
using namespace chess::internal;

int main() {
    const Position closed = parse_fen("4k3/8/2p1p3/2PpP3/3P4/8/8/R3K3 w - - 0 1");
    const Position rook_moved = parse_fen("4k3/8/2p1p3/2PpP3/3P4/8/8/3RK3 w - - 0 1");
    const Position black_to_move = parse_fen("4k3/8/2p1p3/2PpP3/3P4/8/8/R3K3 b - - 0 1");
    const Position open = parse_fen("4k3/8/2p1p3/8/3P4/8/8/R3K3 w - - 0 1");
    CorrectionHistory history;
    assert(history.correct(closed, 100) == 100);

    // Too optimistic by half a pawn, time and again
    for (int i = 0; i < 200; ++i) history.learn(closed, 100, 50, 8);
    assert(std::abs(history.correct(closed, 100) - 50) <= 2);
    // The same pawns, or the same pieces: some of it applies there as well
    assert(history.correct(rook_moved, 300) < 280 && history.correct(rook_moved, 300) > 255);
    assert(history.correct(black_to_move, 100) == 100);   // is a matter of its own
    assert(history.correct(open, 100) < 80 && history.correct(open, 100) > 55);
    assert(history.correct(closed, 0) == 0);              // a known draw stays one

    // The last two moves count as well, but only the same two in the same order
    CorrectionHistory by_moves;
    const int key = CorrectionHistory::moves_key(100, 700), other = CorrectionHistory::moves_key(700, 100);
    assert(key != other && CorrectionHistory::moves_key(-1, 5) == CorrectionHistory::UNKNOWN);
    for (int i = 0; i < 200; ++i) by_moves.learn(closed, 100, 50, 8, key);
    assert(std::abs(by_moves.correct(closed, 100, key) - 50) <= 2);
    assert(by_moves.correct(closed, 100, other) > by_moves.correct(closed, 100, key) + 5);
    assert(by_moves.correct(closed, 100) == by_moves.correct(closed, 100, other));

    // One surprise does not change much, a deep search changes more than a shallow one
    CorrectionHistory shallow, deep;
    shallow.learn(closed, 100, 0, 1);
    deep.learn(closed, 100, 0, 12);
    assert(shallow.correct(closed, 100) > 95);
    assert(deep.correct(closed, 100) < shallow.correct(closed, 100));

    // It never goes further than its limit
    for (int i = 0; i < 1000; ++i) history.learn(closed, 100, 3000, 20);
    assert(history.correct(closed, 100) == 100 + CorrectionHistory::MAX_CORRECTION);
    history.clear();
    assert(history.correct(closed, 100) == 100);

    std::cout << "Correction history tests passed" << std::endl;
    return 0;
}
