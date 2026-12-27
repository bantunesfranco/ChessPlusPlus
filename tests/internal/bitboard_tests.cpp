// The attack tables are internal, but every rule of the game rests on them.
#include <cassert>
#include <iostream>
#include <random>

#include "internal/Bitboard.hpp"

using namespace chess;
using namespace chess::internal;

int main() {
    init_attacks();
    std::mt19937_64 random(1);
    for (int i = 0; i < 64; ++i) {
        const auto sq = (Square)i;
        for (int n = 0; n < 2000; ++n) {
            // From crowded to nearly empty boards
            Bitboard occupancy = random();
            for (int thin = 0; thin < n % 4; ++thin) occupancy &= random();
            assert(rook_attacks(sq, occupancy) == walk_rook_attacks(sq, occupancy));
            assert(bishop_attacks(sq, occupancy) == walk_bishop_attacks(sq, occupancy));
            assert(queen_attacks(sq, occupancy) == (rook_attacks(sq, occupancy) | bishop_attacks(sq, occupancy)));
        }
        assert(popcount(rook_attacks(sq, 0)) == 14);
    }
    // A blocker is attacked, the squares behind it are not
    assert(rook_attacks(Square::A1, 1ULL << (int)Square::A3) ==
           (rook_attacks(Square::A1, 0) & ~0x0101010101000000ULL));
    std::cout << "Bitboard tests passed" << std::endl;
    return 0;
}
