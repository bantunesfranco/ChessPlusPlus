// The transposition table is internal, but what it keeps and what it throws away
// cannot be seen from outside.
#include <cassert>
#include <iostream>

#include "../../src/internal/TranspositionTable.hpp"

using namespace chess;
using namespace chess::internal;

namespace {

const Move MOVE(Square::E2, Square::E4);

/// Different positions that compete for the same place in the table
Hash rival(const int n) { return 0x1234 + (static_cast<Hash>(n + 1) << 40); }

void test_round_trip() {
    TranspositionTable table(1);
    assert(!table.lookup(rival(0)));
    table.store(rival(0), -(CHECKMATE - 3), 7, Bound::LOWER, MOVE);
    const auto entry = table.lookup(rival(0));
    assert(entry && entry->score == -(CHECKMATE - 3) && entry->depth == 7);
    assert(entry->bound == Bound::LOWER && entry->best_move == MOVE);
    assert(!table.lookup(rival(1)));

    // Every kind of move survives, including the flag and promotion piece
    const Move promotion(Square::A7, Square::B8, MoveFlag::CAPTURE_PROMOTION, PieceType::KNIGHT);
    table.store(rival(1), 0, 0, Bound::EXACT, promotion);
    assert(table.lookup(rival(1))->best_move == promotion);

    table.clear();
    assert(!table.lookup(rival(0)));
}

void test_deep_results_survive() {
    TranspositionTable table(1);
    table.store(rival(0), 10, 12, Bound::EXACT, MOVE);
    for (int i = 1; i < 100; ++i) table.store(rival(i), i, 1, Bound::EXACT, MOVE);
    assert(table.lookup(rival(0)) && table.lookup(rival(0))->depth == 12);
    assert(table.lookup(rival(99)));  // the newest result is always kept

    // Several rivals fit side by side
    table.clear();
    for (int i = 0; i < 4; ++i) table.store(rival(i), i, 5, Bound::EXACT, MOVE);
    for (int i = 0; i < 4; ++i) assert(table.lookup(rival(i)) && table.lookup(rival(i))->score == i);
}

void test_same_position() {
    TranspositionTable table(1);
    table.store(rival(0), 10, 10, Bound::LOWER, MOVE);
    table.store(rival(0), 20, 2, Bound::UPPER, MOVE);
    assert(table.lookup(rival(0))->depth == 10);  // much shallower: not worth it
    table.store(rival(0), 30, 11, Bound::UPPER, MOVE);
    assert(table.lookup(rival(0))->score == 30);

    // A result without a best move does not erase the one already known
    table.store(rival(0), 40, 12, Bound::UPPER, Move());
    assert(table.lookup(rival(0))->score == 40 && table.lookup(rival(0))->best_move == MOVE);
}

void test_old_results_give_way() {
    TranspositionTable table(1);
    for (int i = 0; i < 4; ++i) table.store(rival(i), i, 10, Bound::EXACT, MOVE);
    for (int i = 0; i < 5; ++i) table.new_search();
    for (int i = 4; i < 8; ++i) table.store(rival(i), i, 3, Bound::EXACT, MOVE);
    for (int i = 4; i < 8; ++i) assert(table.lookup(rival(i)));

    // The age counter wraps around without losing its meaning
    for (int i = 0; i < 1000; ++i) {
        table.new_search();
        table.store(rival(i), i, 3, Bound::EXACT, MOVE);
        assert(table.lookup(rival(i)));
    }
}

}  // namespace

int main() {
    static_assert(sizeof(TTEntry) == 16);
    test_round_trip();
    test_deep_results_survive();
    test_same_position();
    test_old_results_give_way();
    std::cout << "Transposition table tests passed" << std::endl;
    return 0;
}
