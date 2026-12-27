// Checks which features of a position the evaluation recognises. What they are worth is
// left to the tuner, so these tests hold for any weights.
#include <cassert>
#include <iostream>
#include <map>
#include <string>
#include <utility>

#include "internal/EvalTerms.hpp"
#include "internal/Fen.hpp"

using namespace chess;
using namespace chess::internal;

namespace {

/// Counts the terms of one side instead of adding them up
struct Counter {
    std::map<std::pair<const Term*, int>, int> counts;
    int squares = 0;

    template <size_t N>
    void add(const std::array<Term, N>& table, const int index = 0) {
        assert(index >= 0 && index < (int)N);
        ++counts[{table.data(), index}];
    }
    void add_square(PieceType, Square, Color) { ++squares; }

    template <size_t N>
    int count(const std::array<Term, N>& table, const int index = 0) const {
        const auto found = counts.find({table.data(), index});
        return found == counts.end() ? 0 : found->second;
    }
    template <size_t N>
    int total(const std::array<Term, N>& table) const {
        int sum = 0;
        for (int i = 0; i < (int)N; ++i) sum += count(table, i);
        return sum;
    }
};

Counter terms(const std::string& placement, const Color color = Color::WHITE) {
    Counter white, black;
    visit_terms(parse_fen(placement + " w - - 0 1"), white, black);
    return color == Color::WHITE ? white : black;
}

void test_pawns() {
    assert(terms("4k3/8/8/8/8/8/PPP5/4K3").total(ISOLATED_PAWN) == 0);
    assert(terms("4k3/8/8/8/8/8/P1P1P2P/4K3").total(ISOLATED_PAWN) == 4);
    assert(terms("4k3/8/8/8/8/P7/1P6/4K3").total(ISOLATED_PAWN) == 0);  // the rank does not matter
    assert(terms("4k3/8/8/8/8/8/P6P/4K3").total(ISOLATED_PAWN) == 2);   // the board does not wrap around

    assert(terms("4k3/8/8/8/8/P7/P7/4K3").total(DOUBLED_PAWN) == 1);
    assert(terms("4k3/8/8/8/8/P7/1P6/4K3").total(DOUBLED_PAWN) == 0);

    assert(terms("4k3/8/8/4P3/8/8/8/4K3").count(PASSED_PAWN, 4) == 1);
    for (const char* held : {"4k3/4p3/8/4P3/8/8/8/4K3", "4k3/3p4/8/4P3/8/8/8/4K3", "4k3/5p2/8/4P3/8/8/8/4K3"})
        assert(terms(held).total(PASSED_PAWN) == 0);
    assert(terms("4k3/8/8/4P3/3p4/8/8/4K3").total(PASSED_PAWN) == 1);   // already past that one
    assert(terms("4k3/7p/8/P7/8/8/8/4K3").total(PASSED_PAWN) == 1);
    assert(terms("4k3/8/8/4P3/4P3/8/8/4K3").total(PASSED_PAWN) == 1);   // only the front one
    assert(terms("4k3/8/8/8/4p3/8/8/4K3", Color::BLACK).count(PASSED_PAWN, 4) == 1);
}

void test_pieces() {
    assert(terms("4k3/8/8/8/8/8/8/2B1KB2").total(BISHOP_PAIR) == 1);
    assert(terms("4k3/8/8/8/8/8/8/2B1K3").total(BISHOP_PAIR) == 0);

    assert(terms("4k3/8/8/8/8/8/8/R3K3").total(ROOK_OPEN_FILE) == 1);
    assert(terms("4k3/p7/8/8/8/8/8/R3K3").total(ROOK_HALF_OPEN_FILE) == 1);
    const Counter closed = terms("4k3/p7/8/8/8/8/P7/R3K3");
    assert(closed.total(ROOK_OPEN_FILE) == 0 && closed.total(ROOK_HALF_OPEN_FILE) == 0);

    // Squares held by own pieces or guarded by enemy pawns do not count
    assert(terms("4k3/8/8/8/3N4/8/8/4K3").count(KNIGHT_MOBILITY, 8) == 1);
    assert(terms("4k3/8/8/8/3N4/8/2P5/4K3").count(KNIGHT_MOBILITY, 7) == 1);    // c2 is taken
    assert(terms("4k3/5p2/8/8/3N4/8/2P5/4K3").count(KNIGHT_MOBILITY, 6) == 1);  // and e6 guarded
    assert(terms("4k3/8/8/8/8/8/1P1P4/2B1K3").count(BISHOP_MOBILITY, 0) == 1);
    assert(terms("4k3/8/8/8/3Q4/8/8/4K3").count(QUEEN_MOBILITY, 27) == 1);
}

void test_connected_pawns() {
    // Side by side or protecting each other, by rank
    assert(terms("4k3/8/8/8/8/8/3PP3/4K3").count(CONNECTED_PAWN, 1) == 2);
    const Counter chain = terms("4k3/8/8/8/4P3/3P4/8/4K3");
    assert(chain.count(CONNECTED_PAWN, 3) == 1 && chain.total(CONNECTED_PAWN) == 1);  // only the protected one
    assert(terms("4k3/8/8/8/8/8/P2P3P/4K3").total(CONNECTED_PAWN) == 0);
    assert(terms("4k3/8/3pp3/8/8/8/8/4K3", Color::BLACK).count(CONNECTED_PAWN, 2) == 2);
}

void test_outposts() {
    const int knight = 0, bishop = 1;
    assert(terms("4k3/8/8/4N3/3P4/8/8/4K3").count(OUTPOST, knight) == 1);
    assert(terms("4k3/8/8/4B3/3P4/8/8/4K3").count(OUTPOST, bishop) == 1);
    assert(terms("4k3/8/8/4N3/8/8/8/4K3").total(OUTPOST) == 0);          // not protected by a pawn
    assert(terms("4k3/3p4/8/4N3/3P4/8/8/4K3").total(OUTPOST) == 0);      // a pawn can chase it away
    assert(terms("4k3/4p3/8/4N3/3P4/8/8/4K3").total(OUTPOST) == 1);      // this one cannot
    assert(terms("4k3/8/8/8/8/4N3/3P4/4K3").total(OUTPOST) == 0);        // too far back
    assert(terms("4k3/8/8/3p4/4n3/8/8/4K3", Color::BLACK).count(OUTPOST, knight) == 1);
}

void test_passed_pawn_details() {
    // Distances of the kings to the square in front of the pawn
    const Counter pawn = terms("4k3/8/8/4P3/3K4/8/8/8");
    assert(pawn.count(PASSED_OWN_KING, 2) == 1 && pawn.count(PASSED_ENEMY_KING, 2) == 1);
    assert(terms("8/8/8/k7/7P/8/8/4K3").count(PASSED_ENEMY_KING, 7) == 1);
    assert(terms("4k3/8/8/8/4P3/8/8/4K3").total(PASSED_OWN_KING) == 1);
    assert(terms("4k3/4p3/8/8/4P3/8/8/4K3").total(PASSED_OWN_KING) == 0);  // not a passed pawn

    assert(terms("4k3/8/4n3/4P3/8/8/8/4K3").count(PASSED_BLOCKED, 4) == 1);
    assert(terms("4k3/8/8/4P3/8/8/8/4K3").total(PASSED_BLOCKED) == 0);
}

void test_threats() {
    const auto type = [](const PieceType t) { return (int)t; };
    assert(terms("4k3/8/8/3r4/4P3/8/8/4K3").count(THREAT_BY_PAWN, type(PieceType::ROOK)) == 1);
    assert(terms("4k3/8/8/3p4/4P3/8/8/4K3").total(THREAT_BY_PAWN) == 0);  // pawns are left to the search
    assert(terms("4k3/8/8/3q4/8/4N3/8/4K3").count(THREAT_BY_MINOR, type(PieceType::QUEEN)) == 1);
    assert(terms("4k3/8/8/3q4/8/8/8/3RK3").count(THREAT_BY_ROOK, type(PieceType::QUEEN)) == 1);

    // Attacked and not protected by anything
    assert(terms("4k3/8/8/3n4/8/8/8/3RK3").count(HANGING) == 1);
    assert(terms("4k3/8/4p3/3n4/8/8/8/3RK3").count(HANGING) == 0);
    assert(terms("4k3/8/8/3N4/8/8/8/3rK3", Color::BLACK).count(HANGING) == 1);
}

void test_king_attack() {
    // One piece near the king is no attack, two are
    assert(terms("6k1/8/8/8/8/8/5R2/4K3").total(KING_ATTACK) == 0);
    assert(terms("6k1/8/8/8/8/8/5R1R/4K3").total(KING_ATTACK) == 1);
    // The most crowded attack stays inside the table (checked in add)
    assert(terms("7k/5pp1/4Q3/3QQQ2/2QQQ3/8/8/K4R2").total(KING_ATTACK) == 1);
}

void test_king_shelter() {
    // The nearest own and enemy pawn in front of the king, on its file and the ones beside it
    assert(terms("4k3/8/8/8/8/8/5PPP/6K1").count(KING_SHELTER, 1) == 3);
    const Counter gap = terms("4k3/8/8/8/6P1/8/5P2/6K1");
    assert(gap.count(KING_SHELTER, 1) == 1 && gap.count(KING_SHELTER, 3) == 1 && gap.count(KING_SHELTER, 0) == 1);
    assert(terms("4k3/8/8/8/8/8/PP6/K7").total(KING_SHELTER) == 2);  // only two files at the edge
    assert(terms("4k3/8/8/8/8/6K1/5PPP/8").count(KING_SHELTER, 0) == 3);  // pawns behind it are no help

    const Counter storm = terms("4k3/8/8/8/7p/8/5PPP/6K1");
    assert(storm.count(PAWN_STORM, 3) == 1 && storm.count(PAWN_STORM, 0) == 2);
    assert(terms("6k1/5ppp/8/7P/8/8/8/4K3", Color::BLACK).count(PAWN_STORM, 3) == 1);
    assert(terms("6k1/5ppp/8/7P/8/8/8/4K3", Color::BLACK).count(KING_SHELTER, 1) == 3);
}

void test_safe_checks() {
    const int knight = (int)PieceType::KNIGHT, rook = (int)PieceType::ROOK, queen = (int)PieceType::QUEEN;
    assert(terms("6k1/8/8/8/8/8/8/R3K3").count(SAFE_CHECK, rook) == 1);   // a8
    assert(terms("6k1/8/8/8/8/8/8/R3K2b").count(SAFE_CHECK, rook) == 0);  // which the bishop guards
    assert(terms("6k1/8/8/3N4/8/8/8/4K3").count(SAFE_CHECK, knight) == 2);  // e7 and f6
    assert(terms("6k1/8/3B4/8/8/8/8/4K3").total(SAFE_CHECK) == 0);        // a dark bishop never reaches g8
    assert(terms("6k1/8/8/8/8/3B4/8/4K3").count(SAFE_CHECK, (int)PieceType::BISHOP) == 1);  // c4; the king takes on h7
    assert(terms("4k3/8/8/8/8/8/8/4K3").total(SAFE_CHECK) == 0);
    assert(terms("k7/8/8/8/8/8/7Q/4K3").count(SAFE_CHECK, queen) > 3);
}

void test_weak_king_squares() {
    assert(terms("6k1/8/8/8/8/8/5R2/4K3").count(WEAK_KING_SQUARES, 2) == 1);     // f7 and f8
    assert(terms("6k1/8/6n1/8/8/8/5R2/4K3").count(WEAK_KING_SQUARES, 1) == 1);   // the knight holds f8
    assert(terms("6k1/8/8/8/8/8/8/4K3").count(WEAK_KING_SQUARES, 0) == 1);
}

void test_everything_is_counted_once() {
    const Counter start = terms("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR");
    assert(start.squares == 16 && start.total(MATERIAL) == 16);
    assert(start.count(MATERIAL, (int)PieceType::PAWN) == 8 && start.count(MATERIAL, (int)PieceType::KING) == 1);
}

}  // namespace

int main() {
    test_pawns();
    test_pieces();
    test_connected_pawns();
    test_outposts();
    test_passed_pawn_details();
    test_threats();
    test_king_attack();
    test_king_shelter();
    test_safe_checks();
    test_weak_king_squares();
    test_everything_is_counted_once();
    std::cout << "Evaluation term tests passed" << std::endl;
    return 0;
}
