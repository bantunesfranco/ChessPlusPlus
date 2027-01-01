// Positions keep some things up to date that could also be worked out from scratch. Plays
// random games and checks after every move that both agree.
#include <algorithm>
#include <cassert>
#include <iostream>
#include <random>
#include <string>

#include "internal/Evaluation.hpp"
#include "internal/Fen.hpp"
#include "internal/Position.hpp"

using namespace chess;
using namespace chess::internal;

namespace {

void check_board(const Position& pos) {
    Bitboard occupied = 0;
    for (int sq = 0; sq < 64; ++sq) {
        int found = 0;
        for (int color = 0; color < 2; ++color)
            for (int type = 0; type < 6; ++type)
                if (get_bit(pos.pieces[color][type], (Square)sq)) {
                    ++found;
                    assert(piece_at(pos, (Square)sq) == make_piece((Color)color, (PieceType)type));
                    occupied |= 1ULL << sq;
                }
        assert(found <= 1);
        if (!found) assert(piece_at(pos, (Square)sq) == Piece::NONE);
    }
    assert(occupied == pos.occupancy_all && occupied == (pos.occupancy[0] | pos.occupancy[1]));
}

/// The hash must not depend on how a position was reached
void check_hash(const Position& pos) {
    Position fresh;
    for (int sq = 0; sq < 64; ++sq)
        if (const Piece piece = piece_at(pos, (Square)sq); piece != Piece::NONE) put_piece(fresh, piece, (Square)sq);
    fresh.side_to_move = pos.side_to_move;
    fresh.castle_rights = pos.castle_rights;
    fresh.en_passant_square = pos.en_passant_square;
    assert((fresh.zobrist_hash ^ state_hash(fresh)) == pos.zobrist_hash);
}

/// Only the king, pinned pieces and en passant can expose the king, unless it is in check
void check_pins(const Position& pos, const MoveList& moves) {
    const Color us = pos.side_to_move;
    if (is_in_check(pos, us)) return;
    const Bitboard suspects = pinned_pieces(pos, us) | pos.pieces[(int)us][(int)PieceType::KING];
    for (const Move move : moves)
        if (!get_bit(suspects, move.from()) && !move.is_en_passant()) assert(keeps_king_safe(pos, move));
}

/// What can be said about a move beforehand has to be true once it is played
void check_check_squares(const Position& pos, const MoveList& moves) {
    if (is_in_check(pos, opposite(pos.side_to_move))) return;
    const CheckSquares squares(pos);
    for (const Move move : moves) {
        const std::optional<bool> foreseen = squares.gives_check(pos, move);
        Position next = pos;
        apply_move(next, move);
        if (is_in_check(next, pos.side_to_move)) continue;  // not legal
        if (foreseen) assert(*foreseen == is_in_check(next, next.side_to_move));
    }
}

/// Out of check, only legal moves are generated, in the same order
void check_evasions(const Position& pos, const MoveList& moves) {
    if (!is_in_check(pos, pos.side_to_move)) return;
    MoveList legal, evasions;
    for (const Move move : moves)
        if (keeps_king_safe(pos, move)) legal.add(move);
    generate_evasions(pos, evasions);
    assert(std::ranges::equal(legal, evasions));
}

/// The evaluation with a memory has to agree with the one that works out everything
void check_evaluation(const Position& pos) {
    static const PieceSquareTables tables;
    static PawnCache cache;
    assert(evaluate(pos, cache) == evaluate(pos, tables));
    assert(evaluate(pos, cache) == evaluate(pos, tables));  // now from memory
}

int play(Position pos, std::mt19937& random) {
    int plies = 0;
    for (; plies < 200; ++plies) {
        check_board(pos);
        check_hash(pos);
        check_evaluation(pos);
        MoveList moves;
        generate_pseudo_legal_moves(pos, moves);
        check_pins(pos, moves);
        check_check_squares(pos, moves);
        check_evasions(pos, moves);
        generate_legal_moves(pos, moves);
        if (moves.empty()) break;
        if (!is_in_check(pos, pos.side_to_move) && random() % 8 == 0) {
            Position passed = pos;
            apply_null_move(passed);
            check_hash(passed);
        }
        apply_move(pos, moves[random() % moves.size()]);
    }
    return plies;
}

void test_pinned_pieces() {
    const auto pinned = [](const std::string& fen) { return pinned_pieces(parse_fen(fen + " w - - 0 1"), Color::WHITE); };
    assert(pinned("k3r3/8/8/8/8/8/4N3/4K3") == 1ULL << (int)Square::E2);
    assert(pinned("k3r3/8/8/8/4P3/8/4N3/4K3") == 0);     // two in the way
    assert(pinned("k3r3/4p3/8/8/8/8/4N3/4K3") == 0);     // and here one of them is not ours
    assert(pinned("k7/8/8/8/7b/8/5N2/4K3") == 1ULL << (int)Square::F2);
    assert(pinned("k7/8/8/8/7r/8/5N2/4K3") == 0);        // a rook does not attack along diagonals
    assert(pinned("k3q3/8/8/8/1q6/8/3NN3/4K3") == ((1ULL << (int)Square::D2) | (1ULL << (int)Square::E2)));
}

}  // namespace

int main() {
    init_attacks();
    test_pinned_pieces();
    std::mt19937 random(1);
    int plies = 0;
    for (const char* fen : {"rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
                            "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
                            "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", "4k3/8/8/3n4/8/8/8/R3K3 w - - 0 1",
                            "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1"})
        for (int game = 0; game < 40; ++game) plies += play(parse_fen(fen), random);
    std::cout << "Position tests passed after " << plies << " random moves" << std::endl;
    return 0;
}
