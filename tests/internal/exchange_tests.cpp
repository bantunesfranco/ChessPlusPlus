// Static exchange evaluation: what a capture wins or loses once all recaptures on the
// same square are played out. Internal, but it has exact right answers.
#include <cassert>
#include <iostream>
#include <string>

#include "internal/Exchange.hpp"
#include "internal/Fen.hpp"

using namespace chess;
using namespace chess::internal;

namespace {

constexpr Score P = 100, N = 320, B = 330, R = 500, Q = 900;

void expect(const std::string& fen, const std::string& uci, const Score wanted) {
    const Position pos = parse_fen(fen);
    MoveList moves;
    generate_legal_moves(pos, moves);
    for (const Move move : moves) {
        if (move.to_uci() != uci) continue;
        const Score score = exchange_score(pos, move);
        std::cout << fen << " " << uci << ": " << score << ", expected " << wanted << std::endl;
        assert(score == wanted);
        return;
    }
    assert(!"The move is not legal");
}

}  // namespace

int main() {
    // Free pieces and even or losing trades
    expect("4k3/8/8/3p4/8/8/8/3RK3 w - - 0 1", "d1d5", P);
    expect("4k3/8/2p5/3p4/8/8/8/3RK3 w - - 0 1", "d1d5", P - R);
    expect("4k3/8/2p5/3p4/4P3/8/8/4K3 w - - 0 1", "e4d5", P - P);
    expect("4k3/8/2p5/3n4/4P3/8/8/4K3 w - - 0 1", "e4d5", N - P);
    expect("3qk3/8/8/3r4/8/8/3R4/3QK3 w - - 0 1", "d2d5", R);  // the queen would not take back

    // The second rook stands behind the first and joins in
    expect("3rk3/8/8/3p4/8/8/3R4/3RK3 w - - 0 1", "d2d5", P);
    expect("3rk3/3r4/8/3p4/8/8/3R4/3RK3 w - - 0 1", "d2d5", P - R);
    // and so does a bishop behind a pawn
    expect("4k3/8/2p5/3p4/4P3/5B2/8/4K3 w - - 0 1", "e4d5", P);

    // The side to capture may stop: the queen does not take a defended pawn
    expect("4k3/8/2n5/4p3/3P4/8/8/4K3 w - - 0 1", "d4e5", P - P);
    expect("4k3/4q3/8/4p3/8/8/4R3/4RK2 w - - 0 1", "e2e5", P);

    // A king only takes what is not defended
    expect("8/8/3k4/3p4/8/8/3R4/3K4 w - - 0 1", "d2d5", P - R);
    expect("8/8/3k4/3p4/8/8/3R4/3RK3 w - - 0 1", "d2d5", P);

    // Special moves
    expect("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1", "e5d6", P);
    expect("4k3/2p5/8/3pP3/8/8/8/4K3 w - d6 0 1", "e5d6", P - P);
    expect("3rk3/4P3/8/8/8/8/8/4K3 w - - 0 1", "e7d8q", R + Q - P - Q);
    expect("8/k3P3/8/8/8/8/8/4K3 w - - 0 1", "e7e8q", Q - P);

    // Quiet moves can lose a piece as well
    expect("4k3/8/2p5/8/8/8/8/3RK3 w - - 0 1", "d1d5", -R);
    expect("4k3/8/8/8/8/8/8/3RK3 w - - 0 1", "d1d5", 0);
    std::cout << "Exchange tests passed" << std::endl;
    return 0;
}
