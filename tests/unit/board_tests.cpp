#include <cassert>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <type_traits>
#include <utility>

#include "chess/Board.hpp"
#include "chess/Move.hpp"
#include "chess/MoveGenerator.hpp"

using namespace chess;

// ============================================================================
// Test Utilities
// ============================================================================

void test_assert(bool condition, const std::string& test_name) {
    if (!condition) {
        std::cerr << "❌ FAILED: " << test_name << std::endl;
        throw std::runtime_error("Test failed: " + test_name);
    }
    std::cout << "✓ " << test_name << std::endl;
}

template <typename Exception, typename Function>
void test_throws(Function function, const std::string& test_name) {
    bool thrown = false;
    try {
        function();
    } catch (const Exception&) {
        thrown = true;
    }
    test_assert(thrown, test_name);
}

const std::string START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

// ============================================================================
// Test: Initialization
// ============================================================================

void test_initialization() {
    std::cout << "\n=== Testing Initialization ===" << std::endl;
    
    Board board;
    board.reset();
    
    test_assert(board.side_to_move() == Color::WHITE, "Starting position is white to move");
    test_assert(board.fullmove_number() == 1, "Starting fullmove number is 1");
    test_assert(board.halfmove_clock() == 0, "Starting halfmove clock is 0");
    test_assert(board.can_castle_kingside(Color::WHITE), "White can castle kingside");
    test_assert(board.can_castle_queenside(Color::WHITE), "White can castle queenside");
    test_assert(board.can_castle_kingside(Color::BLACK), "Black can castle kingside");
    test_assert(board.can_castle_queenside(Color::BLACK), "Black can castle queenside");
    test_assert(board.en_passant_square() == Square::INVALID, "No en passant in starting position");
}

// ============================================================================
// Test: Board Queries
// ============================================================================

void test_board_queries() {
    std::cout << "\n=== Testing Board Queries ===" << std::endl;
    
    Board board;
    board.reset();
    
    // Check piece at starting positions
    test_assert(board.piece_at(Square::E1) == Piece::WHITE_KING, "White king on E1");
    test_assert(board.piece_at(Square::E8) == Piece::BLACK_KING, "Black king on E8");
    test_assert(board.piece_at(Square::A1) == Piece::WHITE_ROOK, "White rook on A1");
    test_assert(board.piece_at(Square::H1) == Piece::WHITE_ROOK, "White rook on H1");
    test_assert(board.piece_at(Square::D1) == Piece::WHITE_QUEEN, "White queen on D1");
    test_assert(board.piece_at(Square::D8) == Piece::BLACK_QUEEN, "Black queen on D8");
    
    // Check piece counts
    auto white_pawns = board.pieces_of_type(Color::WHITE, PieceType::PAWN);
    test_assert(white_pawns.size() == 8, "White has 8 pawns");
    
    auto black_knights = board.pieces_of_type(Color::BLACK, PieceType::KNIGHT);
    test_assert(black_knights.size() == 2, "Black has 2 knights");
    
    auto white_pieces = board.pieces_of_color(Color::WHITE);
    test_assert(white_pieces.size() == 16, "White has 16 pieces");
}

// ============================================================================
// Test: FEN
// ============================================================================

void test_fen() {
    std::cout << "\n=== Testing FEN ===" << std::endl;
    
    Board board;
    board.reset();
    
    std::string fen = board.to_fen();
    std::string expected = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
    test_assert(fen == expected, "Starting position FEN is correct");
    
    // Test loading FEN
    board.load_fen("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1");
    test_assert(board.side_to_move() == Color::BLACK, "FEN: Black to move");
    test_assert(board.en_passant_square() == Square::E3, "FEN: En passant square E3");
    test_assert(board.piece_at(Square::E4) == Piece::WHITE_PAWN, "FEN: White pawn on E4");
}

// ============================================================================
// Test: Move Generation
// ============================================================================

void test_move_generation() {
    std::cout << "\n=== Testing Move Generation ===" << std::endl;
    
    Board board;
    board.reset();
    
    // From starting position, should have 20 legal moves
    // (16 pawn moves: 8 pieces × 2 moves each)
    // (4 knight moves: 2 pieces × 2 moves each)
    MoveList moves;
    board.generate_moves(moves);
    test_assert(moves.size() == 20, "Starting position has 20 legal moves");
    
    // Make a move
    Move e4(Square::E2, Square::E4, MoveFlag::NORMAL);
    board.make_move(e4);
    test_assert(board.side_to_move() == Color::BLACK, "After white move, black to move");
    
    // Black should also have 20 legal moves
    moves.clear();
    board.generate_moves(moves);
    test_assert(moves.size() == 20, "Black has 20 legal moves after 1.e4");
}

// ============================================================================
// Test: Make/Undo Moves
// ============================================================================

void test_make_undo() {
    std::cout << "\n=== Testing Make/Undo Moves ===" << std::endl;
    
    Board board;
    board.reset();
    
    std::string initial_fen = board.to_fen();
    
    // Make move
    Move e4(Square::E2, Square::E4, MoveFlag::NORMAL);
    board.make_move(e4);
    test_assert(board.side_to_move() == Color::BLACK, "After move, side changes");
    test_assert(board.piece_at(Square::E4) == Piece::WHITE_PAWN, "Pawn moved to E4");
    test_assert(board.piece_at(Square::E2) == Piece::NONE, "E2 is empty");
    
    // Undo move
    board.undo_move();
    test_assert(board.to_fen() == initial_fen, "After undo, position restored");
    test_assert(board.side_to_move() == Color::WHITE, "After undo, white to move");
    test_assert(board.piece_at(Square::E2) == Piece::WHITE_PAWN, "Pawn back on E2");
    test_assert(board.piece_at(Square::E4) == Piece::NONE, "E4 is empty");
}

// ============================================================================
// Test: Captures
// ============================================================================

void test_captures() {
    std::cout << "\n=== Testing Captures ===" << std::endl;
    
    Board board;
    // Position with a capture available
    board.load_fen("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1");
    
    // Black plays d5
    Move d5(Square::D7, Square::D5, MoveFlag::NORMAL);
    board.make_move(d5);
    
    // White captures: e4xd5
    Move capture(Square::E4, Square::D5, MoveFlag::CAPTURE);
    board.make_move(capture);
    
    test_assert(board.piece_at(Square::D5) == Piece::WHITE_PAWN, "White pawn on D5 after capture");
    test_assert(board.piece_at(Square::E4) == Piece::NONE, "E4 empty after capture");
    test_assert(board.halfmove_clock() == 0, "Halfmove clock reset on capture");
    
    // Undo capture
    board.undo_move();
    test_assert(board.piece_at(Square::E4) == Piece::WHITE_PAWN, "Pawn back on E4");
    test_assert(board.piece_at(Square::D5) == Piece::BLACK_PAWN, "Black pawn restored");
}

// ============================================================================
// Test: Castling
// ============================================================================

void test_castling() {
    std::cout << "\n=== Testing Castling ===" << std::endl;
    
    Board board;
    // Position where white can castle kingside
    board.load_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQK2R w KQkq - 0 1");
    
    // Generate moves - should include castling
    MoveList moves;
    board.generate_moves(moves);
    
    // Find castling move
    bool found_castle = false;
    for (auto& move : moves) {
        if (move.is_castling() && move.to() == Square::G1) {
            found_castle = true;
            break;
        }
    }
    test_assert(found_castle, "Castling move generated");
    
    // Execute castling
    Move castle(Square::E1, Square::G1, MoveFlag::CASTLING);
    board.make_move(castle);
    
    test_assert(board.piece_at(Square::G1) == Piece::WHITE_KING, "King on G1 after castling");
    test_assert(board.piece_at(Square::F1) == Piece::WHITE_ROOK, "Rook on F1 after castling");
    test_assert(board.piece_at(Square::E1) == Piece::NONE, "E1 empty after castling");
    test_assert(board.piece_at(Square::H1) == Piece::NONE, "H1 empty after castling");
    test_assert(!board.can_castle_kingside(Color::WHITE), "Can't castle again after castling");
    
    // Undo castling
    board.undo_move();
    test_assert(board.piece_at(Square::E1) == Piece::WHITE_KING, "King back on E1");
    test_assert(board.piece_at(Square::H1) == Piece::WHITE_ROOK, "Rook back on H1");
    test_assert(board.can_castle_kingside(Color::WHITE), "Can castle again after undo");
}

// ============================================================================
// Test: Promotions
// ============================================================================

void test_promotion() {
    std::cout << "\n=== Testing Promotions ===" << std::endl;
    
    Board board;
    // White pawn on E7, ready to promote
    board.load_fen("k7/4P3/8/8/8/8/8/7K w - - 0 1");
    
    // Generate moves
    MoveList moves;
    board.generate_moves(moves);
    
    // Count promotion moves (should be 4: Q, R, B, N)
    int promotion_count = 0;
    for (auto& move : moves) {
        if (move.is_promotion()) {
            promotion_count++;
        }
    }
    test_assert(promotion_count == 4, "Four promotion moves generated");
    
    // Execute promotion to Queen
    Move promotion(Square::E7, Square::E8, MoveFlag::PROMOTION, PieceType::QUEEN);
    board.make_move(promotion);
    
    test_assert(board.piece_at(Square::E8) == Piece::WHITE_QUEEN, "Pawn promoted to queen");
    test_assert(board.piece_at(Square::E7) == Piece::NONE, "E7 empty after promotion");
    
    // Undo promotion
    board.undo_move();
    test_assert(board.piece_at(Square::E7) == Piece::WHITE_PAWN, "Pawn restored after undo");
    test_assert(board.piece_at(Square::E8) == Piece::NONE, "E8 empty after undo");
}

// ============================================================================
// Test: Check/Checkmate/Stalemate
// ============================================================================

void test_check_mate_stalemate() {
    std::cout << "\n=== Testing Check/Checkmate/Stalemate ===" << std::endl;
    
    Board board;
    
    // ========================================================================
    // Test 1: Check (not checkmate)
    // ========================================================================
    // Position: Black king on H8, white queen on F6, white king on G6
    // Black king IS in check from queen
    // Black HAS legal moves (can move king)
    board.load_fen("7k/8/5QK1/8/8/8/8/8 b - - 0 1");
    test_assert(board.is_in_check(), "Black king is in check from queen");

    MoveList check_moves;
    board.generate_moves(check_moves);
    test_assert(!check_moves.empty(), "Black has legal moves despite check");
    test_assert(!board.is_checkmate(), "Not checkmate - black has moves");

    // ========================================================================
    // Test 2: Checkmate (fool's mate)
    // ========================================================================
    // Black king on E8, White queen on H5
    // Black king IS in check
    // Black has NO legal moves
    board.load_fen("rnbqkbnr/ppppp2p/8/5ppQ/4P3/2N5/PPPP1PPP/R1B1KBNR b KQkq - 1 3");

    MoveList mate_moves;
    board.generate_moves(mate_moves);
    test_assert(mate_moves.empty(), "Black has no legal moves");
    test_assert(board.is_checkmate(), "Position is checkmate");

    // ========================================================================
    // Test 3: Checkmate (back rank)
    // ========================================================================
    // Classic back rank mate: white king trapped on 1st rank by black rook on 1st and 2nd
    board.load_fen("6k1/8/8/8/8/8/r7/2K4r w - - 0 1");
    test_assert(board.is_in_check(), "White king in check from rook");

    MoveList backrank_moves;
    board.generate_moves(backrank_moves);
    test_assert(backrank_moves.empty(), "White has no escape moves");
    test_assert(board.is_checkmate(), "Back rank mate");

    // ========================================================================
    // Test 4: Stalemate (classic)
    // ========================================================================
    // Black king on A8, white king on B6, white queen on C7
    // Black king is NOT in check
    // Black king cannot move anywhere (surrounded)
    // Black has NO pieces and NO legal moves
    board.load_fen("k7/2Q5/1K6/8/8/8/8/8 b - - 0 1");
    test_assert(!board.is_in_check(), "Black not in check");

    MoveList stale_moves;
    board.generate_moves(stale_moves);
    test_assert(stale_moves.empty(), "Black has no legal moves");
    test_assert(!board.is_checkmate(), "Not checkmate (not in check)");
    test_assert(board.is_stalemate(), "Position is stalemate");

    // ========================================================================
    // Test 5: Another Stalemate
    // ========================================================================
    // Black king on F8, black rook on F7, white king on H8
    // Similar idea: black king boxed in, no pieces, not in check
    board.load_fen("5k1K/5r2/8/8/8/8/8/8 w - - 1 2");

    MoveList stale_moves_2;
    board.generate_moves(stale_moves_2);
    test_assert(!board.is_in_check(), "White king not in check (not attacked)");
    test_assert(stale_moves_2.empty(), "White has no legal moves");
    test_assert(board.is_stalemate(), "Position is stalemate");

    // ========================================================================
    // Test 6: Not Stalemate - Has Pieces
    // ========================================================================
    // Black king on H8, black pawn on H7, white king on F6
    // Black NOT in check
    // Black HAS legal moves (pawn can move)
    board.load_fen("7k/7p/5K2/8/8/8/8/8 b - - 0 1");
    test_assert(!board.is_in_check(), "Black not in check");

    MoveList not_stale;
    board.generate_moves(not_stale);
    test_assert(!not_stale.empty(), "Black has legal pawn moves");
    test_assert(!board.is_stalemate(), "Not stalemate - has pieces that can move");
}

// ============================================================================
// Test: 50-Move Rule
// ============================================================================

void test_50_move_rule() {
    std::cout << "\n=== Testing 50-Move Rule ===" << std::endl;
    
    Board board;
    board.load_fen("7k/8/6K1/8/8/8/1N6/8 w - - 99 1");
    
    test_assert(board.halfmove_clock() == 99, "Halfmove clock at 99");
    test_assert(!board.is_50_move_draw(), "Not a draw at 99 halfmoves");
    
    // Make a non-pawn, non-capture move
    Move knight(Square::B2, Square::C4, MoveFlag::NORMAL);
    board.make_move(knight);
    
    test_assert(board.halfmove_clock() == 100, "Halfmove clock at 100");
    test_assert(board.is_50_move_draw(), "Draw by 50-move rule at 100 halfmoves");
}

// ============================================================================
// Test: En Passant
// ============================================================================

void test_en_passant() {
    std::cout << "\n=== Testing En Passant ===" << std::endl;
    
    Board board;
    // Position with en passant available
    board.load_fen("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1");
    test_assert(board.en_passant_square() == Square::E3, "En passant square set");
    
    // Black plays d5 (another 2-square pawn move)
    // En passant square should now be for the black pawn
    Move d5(Square::D7, Square::D5, MoveFlag::NORMAL);
    board.make_move(d5);
    test_assert(board.piece_at(Square::D7) == Piece::NONE, "D7 empty after move");
    test_assert(board.piece_at(Square::D5) == Piece::BLACK_PAWN, "Black pawn on D5");
    test_assert(board.en_passant_square() == Square::D6, "En passant updated to D6");

    // White captures en passant: e4xd5
    Move e4d5(Square::E4, Square::D5, MoveFlag::CAPTURE);
    board.make_move(e4d5);
    test_assert(board.piece_at(Square::E4) == Piece::NONE, "E4 empty after capture");
    test_assert(board.piece_at(Square::D5) == Piece::WHITE_PAWN, "White pawn on D5 after capture");

    // Push another pawn move to set up en passant for white
    Move c5 (Square::C7, Square::C5, MoveFlag::NORMAL);
    board.make_move(c5);
    test_assert(board.piece_at(Square::C7) == Piece::NONE, "C7 empty after move");
    test_assert(board.piece_at(Square::C5) == Piece::BLACK_PAWN, "Black pawn on C5");
    test_assert(board.en_passant_square() == Square::C6, "En passant updated to C6");

    // White captures en passant: d5xc6
    Move d5c6_ep(Square::D5, Square::C6, MoveFlag::EN_PASSANT);
    board.make_move(d5c6_ep);
    test_assert(board.piece_at(Square::C5) == Piece::NONE, "C5 empty after en passant capture");
    test_assert(board.piece_at(Square::C6) == Piece::WHITE_PAWN, "Pawn captured en passant on C6");
}

// ============================================================================
// Test: Move History
// ============================================================================

void test_move_history() {
    std::cout << "\n=== Testing Move History ===" << std::endl;
    
    Board board;
    board.reset();
    
    test_assert(board.move_history().size() == 0, "No moves initially");
    
    // Make some moves
    Move e4(Square::E2, Square::E4, MoveFlag::NORMAL);
    board.make_move(e4);
    test_assert(board.move_history().size() == 1, "One move in history");
    
    Move e5(Square::E7, Square::E5, MoveFlag::NORMAL);
    board.make_move(e5);
    test_assert(board.move_history().size() == 2, "Two moves in history");
    
    auto history = board.move_history();
    test_assert(history[0].from() == Square::E2 && history[0].to() == Square::E4, "First move correct");
    test_assert(history[1].from() == Square::E7 && history[1].to() == Square::E5, "Second move correct");
}

// ============================================================================
// Test: Zobrist Hashing
// ============================================================================

void test_zobrist_hash() {
    std::cout << "\n=== Testing Zobrist Hash ===" << std::endl;
    
    Board board1, board2;
    board1.reset();
    board2.reset();
    
    test_assert(board1.zobrist_hash() == board2.zobrist_hash(), "Same positions have same hash");
    
    Move e4(Square::E2, Square::E4, MoveFlag::NORMAL);
    board1.make_move(e4);
    
    test_assert(board1.zobrist_hash() != board2.zobrist_hash(), "Different positions have different hash");
    
    board2.make_move(e4);
    test_assert(board1.zobrist_hash() == board2.zobrist_hash(), "Same positions have same hash again");
}

// ============================================================================
// Test: Position Validation
// ============================================================================

void test_position_validation() {
    std::cout << "\n=== Testing Position Validation ===" << std::endl;
    
    Board board;
    board.reset();
    
    test_assert(board.is_valid_position(), "Starting position is valid");
    
    // Load a valid position
    board.load_fen("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1");
    test_assert(board.is_valid_position(), "Custom valid position is valid");

    board.load_fen("4k3/8/8/8/8/P7/PPPPPPPP/4K3 w - - 0 1");
    test_assert(!board.is_valid_position(), "Nine pawns are not reachable");
    board.load_fen("4k3/8/8/8/8/8/PPPPPPPP/QQ2K3 w - - 0 1");
    test_assert(!board.is_valid_position(), "Two queens and eight pawns are not reachable");
    board.load_fen("4k3/8/8/8/8/8/PPPPPPP1/QQ2K3 w - - 0 1");
    test_assert(board.is_valid_position(), "Two queens and seven pawns are reachable");
}

// ============================================================================
// Test: Game Result
// ============================================================================

void test_game_result() {
    std::cout << "\n=== Testing Game Result ===" << std::endl;
    
    Board board;
    board.reset();
    
    // Ongoing game
    test_assert(!board.is_game_over(), "Starting position game not over");
    test_assert(!board.game_result().has_value(), "No result for ongoing game");
    
    // Checkmate (white wins)
    board.load_fen("5Q1k/8/6K1/8/8/8/8/8 b - - 0 1");
    test_assert(board.is_game_over(), "Checkmate game is over");
    test_assert(board.game_result().value() == 1.0, "White wins in checkmate");
    
    // Stalemate
    board.load_fen("k7/8/K7/8/8/8/8/1R6 b - - 0 1");
    test_assert(board.is_game_over(), "Stalemate game is over");
    test_assert(board.game_result().value() == 0.5, "Stalemate is draw");
}

// ============================================================================
// Test: Display
// ============================================================================

void test_display() {
    std::cout << "\n=== Testing Display ===" << std::endl;
    
    Board board;
    board.reset();
    
    std::string display = board.to_string();
    test_assert(!display.empty(), "Board display is not empty");
    test_assert(display.find("r n b q k b n r") != std::string::npos, "Display shows pieces");
}

// ============================================================================
// Test: Construction, Copy and Move
// ============================================================================

void test_construction() {
    std::cout << "\n=== Testing Construction ===" << std::endl;

    static_assert(std::is_nothrow_move_constructible_v<Board>);
    static_assert(std::is_nothrow_move_assignable_v<Board>);

    Board board;
    test_assert(board.to_fen() == START_FEN, "Default board is the starting position");

    Board copy = board;
    copy.make_move(Move(Square::E2, Square::E4));
    test_assert(board.to_fen() == START_FEN, "Changing a copy leaves the original alone");

    const std::string fen = copy.to_fen();
    const Board moved = std::move(copy);
    test_assert(moved.to_fen() == fen, "Moving keeps the position");
}

// ============================================================================
// Test: Legality
// ============================================================================

void test_legality() {
    std::cout << "\n=== Testing Legality ===" << std::endl;

    Board board;
    test_assert(board.is_legal_move(Move(Square::E2, Square::E4)), "e2e4 is legal");
    test_assert(!board.is_legal_move(Move(Square::E2, Square::E6)), "Pawn cannot jump four ranks");
    test_assert(!board.is_legal_move(Move(Square::A1, Square::H6)), "Rook cannot move like that");
    test_assert(!board.is_legal_move(Move(Square::E7, Square::E5)), "Cannot move the opponent's pawn");
    test_assert(!board.is_legal_move(Move(Square::E4, Square::E5)), "Cannot move from an empty square");
    test_assert(!board.is_legal_move(Move()), "Default move is not legal");

    test_throws<std::invalid_argument>([&] { board.make_move(Move(Square::E2, Square::E6)); },
                                       "make_move rejects an illegal move");
    test_assert(board.to_fen() == START_FEN, "Rejected move leaves the board unchanged");
    test_throws<std::runtime_error>([&] { board.undo_move(); }, "Nothing to undo");

    // The flag is worked out by the board, so plain from/to moves are enough.
    board.load_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    board.make_move(Move(Square::E1, Square::G1));
    test_assert(board.piece_at(Square::F1) == Piece::WHITE_ROOK, "Unflagged castling moves the rook");
    test_assert(board.move_history().back().is_castling(), "History has the castling flag");

    board.load_fen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1");
    board.make_move(Move(Square::E5, Square::D6));
    test_assert(board.piece_at(Square::D5) == Piece::NONE, "Unflagged en passant removes the pawn");

    board.load_fen("k7/4P3/8/8/8/8/8/7K w - - 0 1");
    test_assert(!board.is_legal_move(Move(Square::E7, Square::E8)), "Promotion needs a piece");
}

// ============================================================================
// Test: Pawn Attacks
// ============================================================================

void test_pawn_checks() {
    std::cout << "\n=== Testing Pawn Checks ===" << std::endl;

    Board board;
    board.load_fen("4k3/8/8/8/8/3p4/4K3/8 w - - 0 1");
    test_assert(board.is_in_check(), "Black pawn on D3 checks E2");
    board.load_fen("4k3/3P4/8/8/8/8/8/4K3 b - - 0 1");
    test_assert(board.is_in_check(), "White pawn on D7 checks E8");
    board.load_fen("4k3/8/8/8/3K4/3p4/8/8 w - - 0 1");
    test_assert(!board.is_in_check(), "Pawn does not attack straight back");
}

// ============================================================================
// Test: Castling Rights
// ============================================================================

void test_castling_rights() {
    std::cout << "\n=== Testing Castling Rights ===" << std::endl;

    const std::string fen = "r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1";
    Board board;
    board.load_fen(fen);
    board.make_move(Move(Square::E1, Square::E2));
    test_assert(!board.can_castle_kingside(Color::WHITE) && !board.can_castle_queenside(Color::WHITE),
                "King move loses both rights");
    test_assert(board.can_castle_kingside(Color::BLACK), "Black keeps its rights");

    board.load_fen(fen);
    board.make_move(Move(Square::H1, Square::H8));
    test_assert(!board.can_castle_kingside(Color::WHITE), "Moved rook loses its right");
    test_assert(!board.can_castle_kingside(Color::BLACK), "Captured rook loses its right");
    test_assert(board.can_castle_queenside(Color::BLACK), "Other rook keeps its right");
}

// ============================================================================
// Test: Counters, En Passant Square
// ============================================================================

void test_counters() {
    std::cout << "\n=== Testing Counters ===" << std::endl;

    Board board;
    board.make_move(Move(Square::G1, Square::F3));
    test_assert(board.en_passant_square() == Square::INVALID, "Knight move sets no en passant square");
    test_assert(board.fullmove_number() == 1, "Fullmove number stays after White's move");
    board.make_move(Move(Square::G8, Square::F6));
    test_assert(board.fullmove_number() == 2, "Fullmove number advances after Black's move");
    test_assert(board.to_fen() == "rnbqkb1r/pppppppp/5n2/8/8/5N2/PPPPPPPP/RNBQKB1R w KQkq - 2 2", "FEN after two moves");
}

// ============================================================================
// Test: Captures and Promotions
// ============================================================================

void test_capture_generation() {
    std::cout << "\n=== Testing Capture Generation ===" << std::endl;

    Board board;
    MoveList moves;

    // e7 can take d8 (four promotions) or advance is blocked by the king on e8.
    board.load_fen("3rk3/4P3/8/8/8/8/8/4K3 w - - 0 1");
    board.generate_captures(moves);
    test_assert(moves.size() == 4, "Promotion captures are captures");
    for (const Move move : moves)
        test_assert(move.is_capture() && move.is_promotion(), "Move is a capture and a promotion");

    board.load_fen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1");
    board.generate_captures(moves);
    test_assert(moves.size() == 1 && moves[0].is_en_passant() && moves[0].is_capture(), "En passant is a capture");

    board.load_fen("k7/4P3/8/8/8/8/8/7K w - - 0 1");
    board.generate_captures(moves);
    test_assert(moves.empty(), "Quiet promotions are not captures");
    MoveGenerator::generate_tactical_moves(board, moves);
    test_assert(moves.size() == 4, "Quiet promotions are tactical moves");
}

// ============================================================================
// Test: Repetition
// ============================================================================

void test_repetition() {
    std::cout << "\n=== Testing Repetition ===" << std::endl;

    Board board;
    const auto shuffle = [&] {
        board.make_move(Move(Square::G1, Square::F3));
        board.make_move(Move(Square::G8, Square::F6));
        board.make_move(Move(Square::F3, Square::G1));
        board.make_move(Move(Square::F6, Square::G8));
    };
    shuffle();
    test_assert(board.position_repetitions() == 1, "Position occurred once before");
    test_assert(!board.is_threefold_repetition(), "Second occurrence is not a draw");
    shuffle();
    test_assert(board.is_threefold_repetition(), "Third occurrence is a draw");
    test_assert(board.game_result() == 0.5, "Threefold repetition is scored as a draw");

    // A double push that nobody can capture does not make the position different.
    Board pushed, loaded;
    pushed.make_move(Move(Square::E2, Square::E4));
    loaded.load_fen("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1");
    test_assert(pushed.zobrist_hash() == loaded.zobrist_hash(), "Unusable en passant square is not hashed");

    pushed.load_fen("4k3/8/8/8/8/8/8/1R2K3 w - - 0 1");
    loaded.load_fen("4k3/8/8/8/8/8/8/2R1K3 w - - 0 1");
    test_assert(pushed.zobrist_hash() != loaded.zobrist_hash(), "Hash depends on the square");
}

// ============================================================================
// Test: Insufficient Material
// ============================================================================

void test_insufficient_material() {
    std::cout << "\n=== Testing Insufficient Material ===" << std::endl;

    Board board;
    const std::pair<const char*, const char*> drawn[] = {
        {"4k3/8/8/8/8/8/8/4K3 w - - 0 1", "Bare kings"},
        {"4k3/8/8/8/8/8/8/2B1K3 w - - 0 1", "One bishop"},
        {"1n2k3/8/8/8/8/8/8/4K3 w - - 0 1", "One knight"},
        {"4kb2/8/8/8/8/8/8/2B1K3 w - - 0 1", "Bishops on the same colour"},
    };
    for (const auto& [fen, what] : drawn) {
        board.load_fen(fen);
        test_assert(board.is_insufficient_material(), std::string(what) + ": nobody can mate");
        test_assert(board.is_game_over() && board.game_result() == 0.5, std::string(what) + ": game is drawn");
    }

    // Mate is possible in all of these, even if it often cannot be forced
    const std::pair<const char*, const char*> playable[] = {
        {"2b1k3/8/8/8/8/8/8/2B1K3 w - - 0 1", "Bishops on opposite colours"},
        {"4k3/8/8/8/8/8/8/1NN1K3 w - - 0 1", "Two knights"},
        {"1n2k3/8/8/8/8/8/8/1N2K3 w - - 0 1", "Knight each"},
        {"1n2k3/8/8/8/8/8/8/2B1K3 w - - 0 1", "Bishop against knight"},
        {"4k3/8/8/8/8/8/4P3/4K3 w - - 0 1", "One pawn"},
        {"4k3/8/8/8/8/8/8/R3K3 w - - 0 1", "One rook"},
        {"4k3/8/8/8/8/8/8/3QK3 w - - 0 1", "One queen"},
    };
    for (const auto& [fen, what] : playable) {
        board.load_fen(fen);
        test_assert(!board.is_insufficient_material(), std::string(what) + ": mate is possible");
        test_assert(!board.is_game_over(), std::string(what) + ": game goes on");
    }
}

// ============================================================================
// Test: FEN Errors
// ============================================================================

void test_fen_errors() {
    std::cout << "\n=== Testing FEN Errors ===" << std::endl;

    const std::pair<const char*, const char*> bad[] = {
        {"", "empty string"},
        {"4k3/8/8/8/8/8/8/4K3 w - -", "missing clocks"},
        {"4k3/8/8/8/8/8/8/4K3 w - - 0 1 x", "extra field"},
        {"4k3/8 w - - 0 1", "missing ranks"},
        {"4k3/8/8/8/8/8/8/8/4K3 w - - 0 1", "too many ranks"},
        {"4k3/9/8/8/8/8/8/4K3 w - - 0 1", "rank too long"},
        {"4k3/7/8/8/8/8/8/4K3 w - - 0 1", "rank too short"},
        {"4k3/8/8/8/8/8/8/4K2x w - - 0 1", "unknown piece"},
        {"8/8/8/8/8/8/8/4K3 w - - 0 1", "missing king"},
        {"4k3/8/8/8/8/8/8/K3K3 w - - 0 1", "two white kings"},
        {"4k2P/8/8/8/8/8/8/4K3 w - - 0 1", "pawn on the last rank"},
        {"4k3/8/8/8/8/8/8/4K3 x - - 0 1", "bad side to move"},
        {"4k3/8/8/8/8/8/8/4K3 w X - 0 1", "bad castling letter"},
        {"4k3/8/8/8/8/8/8/4K3 w K - 0 1", "castling right without a rook"},
        {"4k3/8/8/8/8/8/8/4K3 w - e9 0 1", "bad en passant square"},
        {"4k3/8/8/8/8/8/8/4K3 w - e6 0 1", "en passant without a pawn"},
        {"4k3/8/8/8/8/8/8/4K3 w - - -1 1", "negative halfmove clock"},
        {"4k3/8/8/8/8/8/8/4K3 w - - 0 0", "fullmove number zero"},
        {"4k3/8/8/8/8/8/8/4K3 w - - 0 1x", "trailing characters in a number"},
        {"4k3/4R3/8/8/8/8/8/4K3 w - - 0 1", "side not to move in check"},
    };

    Board board;
    board.make_move(Move(Square::E2, Square::E4));
    const std::string before = board.to_fen();
    for (const auto& [fen, what] : bad)
        test_throws<std::invalid_argument>([&] { board.load_fen(fen); }, std::string("Rejects ") + what);
    test_assert(board.to_fen() == before, "Failed load leaves the position unchanged");
    test_assert(board.move_history().size() == 1, "Failed load leaves the history unchanged");

    board.load_fen("4k3/8/8/8/8/8/8/4K3 w - - 0 1");
    test_assert(board.move_history().empty(), "Loading clears the history");
}

// ============================================================================
// Test: Moves and Helpers
// ============================================================================

void test_moves() {
    std::cout << "\n=== Testing Moves ===" << std::endl;

    test_assert(Move(Square::E2, Square::E4).to_uci() == "e2e4", "UCI of a plain move");
    test_assert(Move(Square::E7, Square::E8, MoveFlag::PROMOTION, PieceType::KNIGHT).to_uci() == "e7e8n",
                "UCI of a promotion");
    test_assert(Move::from_uci("e2e4") == Move(Square::E2, Square::E4), "Parses a plain move");
    test_assert(Move::from_uci("a2a1q").promotion() == PieceType::QUEEN, "Parses a promotion");
    for (const char* text : {"", "e2", "e2e9", "e2e4e5", "e7e8k", "e7e8Q", "0000"})
        test_throws<std::invalid_argument>([&] { (void)Move::from_uci(text); }, std::string("Rejects UCI '") + text + "'");

    Board board;
    board.load_fen("3rk3/4P3/8/8/8/8/8/4K3 w - - 0 1");
    board.make_move(Move::from_uci("e7d8q"));
    test_assert(board.piece_at(Square::D8) == Piece::WHITE_QUEEN, "UCI promotion capture can be played");

    test_throws<std::invalid_argument>([] { (void)Move(Square::INVALID, Square::E4); }, "Move needs real squares");
    test_assert(board.piece_at(Square::INVALID) == Piece::NONE, "No piece on the invalid square");
    test_assert(board.pieces_of_type(Color::WHITE, PieceType::NONE).empty(), "No pieces of type NONE");
    test_assert(get_piece_type(Piece::NONE) == PieceType::NONE, "Type of no piece is NONE");
}

// ============================================================================
// Main Test Runner
// ============================================================================

int main() {
    try {
        std::cout << "╔════════════════════════════════════════╗" << std::endl;
        std::cout << "║    Chess Board Comprehensive Test      ║" << std::endl;
        std::cout << "╚════════════════════════════════════════╝" << std::endl;
        
        test_initialization();
        test_board_queries();
        test_fen();
        test_move_generation();
        test_make_undo();
        test_captures();
        test_castling();
        test_promotion();
        test_check_mate_stalemate();
        test_50_move_rule();
        test_en_passant();
        test_move_history();
        test_zobrist_hash();
        test_position_validation();
        test_game_result();
        test_display();
        test_construction();
        test_legality();
        test_pawn_checks();
        test_castling_rights();
        test_counters();
        test_capture_generation();
        test_repetition();
        test_insufficient_material();
        test_fen_errors();
        test_moves();
        
        std::cout << "\n╔════════════════════════════════════════╗" << std::endl;
        std::cout << "║          ✓ ALL TESTS PASSED            ║" << std::endl;
        std::cout << "╚════════════════════════════════════════╝" << std::endl;
        
        return 0;
    }
    catch (const std::exception& e) {
        std::cerr << "\n╔════════════════════════════════════════╗" << std::endl;
        std::cerr << "║         ❌ TEST FAILED                  ║" << std::endl;
        std::cerr << "╚════════════════════════════════════════╝" << std::endl;
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
}