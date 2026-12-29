#include <cassert>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <vector>

#include "chess.hpp"

using namespace chess;
using namespace std::chrono_literals;

void test_finds_tactics() {
    std::cout << "\n=== Testing Tactics ===" << std::endl;

    struct Case { const char* fen; const char* best; };
    const Case cases[] = {
        {"rnb1kbnr/pppppppp/8/3q4/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 1", "e4d5"},  // White takes a free queen
        {"4k3/8/8/4p3/3Q4/8/8/4K3 b - - 0 1", "e5d4"},                              // so does Black
        {"6k1/5ppp/8/8/8/8/8/R3K3 w - - 0 1", "a1a8"},                              // White mates in one
        {"r3k3/8/8/8/8/8/5PPP/6K1 b - - 0 1", "a8a1"},                              // so does Black
    };
    for (const auto& [fen, best] : cases) {
        Board board;
        board.load_fen(fen);
        for (int depth = 1; depth <= 4; ++depth) {
            Engine engine;
            const SearchResult result = engine.find_best_move(board, {.depth = depth});
            std::cout << fen << " depth " << depth << ": " << result.best_move->to_uci()
                      << " (" << result.score << ")" << std::endl;
            assert(result.best_move->to_uci() == best);
            assert(result.score > 0);
        }
    }
}

void test_plays_legal_moves() {
    std::cout << "\n=== Testing Legal Replies ===" << std::endl;

    Board board;
    board.load_fen("rnbqkbnr/pppppppp/8/8/4P3/5Q2/PPPP1PPP/RNB1KBNR b KQkq - 0 1");
    Engine engine;
    const SearchResult result = engine.find_best_move(board, {.time = 2ms});
    board.make_move(*result.best_move);  // throws if illegal
    assert(board.is_valid_position());
}

void test_mate_scores() {
    std::cout << "\n=== Testing Mate Scores ===" << std::endl;

    Board board;
    Engine engine;

    board.load_fen("6k1/5ppp/8/8/8/8/8/R3K3 w - - 0 1");
    SearchResult result = engine.find_best_move(board, {.depth = 3});
    assert(result.score == CHECKMATE - 1);
    assert(is_mate(result.score) && mate_distance(result.score) == 1);

    // Two rooks: 1.Rb7 and 2.Ra8#
    board.load_fen("7k/8/8/8/8/8/1R6/R3K3 w - - 0 1");
    result = engine.find_best_move(board, {.depth = 4});
    assert(result.score == CHECKMATE - 3);
    assert(mate_distance(result.score) == 2);

    // Seen from the losing side
    board.make_move(*result.best_move);
    result = engine.find_best_move(board, {.depth = 4});
    assert(result.score == -(CHECKMATE - 2));
}

void test_finished_games() {
    std::cout << "\n=== Testing Finished Games ===" << std::endl;

    Board board;
    Engine engine;

    board.load_fen("5Q1k/8/6K1/8/8/8/8/8 b - - 0 1");  // checkmate
    SearchResult result = engine.find_best_move(board, {.depth = 2});
    assert(!result.best_move && result.score == -CHECKMATE);

    board.load_fen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1");  // stalemate: h8 is not attacked
    assert(!board.is_in_check() && board.is_stalemate());
    result = engine.find_best_move(board, {.depth = 2});
    assert(!result.best_move && result.score == STALEMATE);
}

void test_draw_detection() {
    std::cout << "\n=== Testing Draw Detection ===" << std::endl;

    // White is a queen down, but the checks on e8 and h5 repeat forever.
    Board board;
    board.load_fen("6k1/6p1/8/7Q/8/8/1q4PP/r5BK w - - 0 1");
    Engine engine;
    const SearchResult result = engine.find_best_move(board, {.depth = 5});
    assert(result.score == 0);

    // Black takes the last pawn, and a lone bishop cannot win however well it stands
    board.load_fen("8/8/8/8/8/3k4/4P3/B6K b - - 0 1");
    const SearchResult takes = engine.find_best_move(board, {.depth = 4});
    assert(takes.best_move->to_uci() == "d3e2" && takes.score == 0);

    // The king is next to the corner that the bishop does not cover. Black must not believe
    // that promoting to a rook wins because White is too far behind to bother taking it.
    for (const char* fen : {"8/8/8/4b2p/6k1/8/8/6K1 b - - 5 4", "7k/8/6KP/5B2/8/8/8/8 w - - 0 1"}) {
        Engine fresh;
        board.load_fen(fen);
        for (int depth = 1; depth <= 14; ++depth) assert(fresh.find_best_move(board, {.depth = depth}).score == 0);
    }

    // The next quiet move draws by the 50-move rule, however big the advantage.
    board.load_fen("7k/8/8/8/8/8/8/KQ6 w - - 99 80");
    assert(engine.find_best_move(board, {.depth = 3}).score == 0);
}

void test_features_agree() {
    std::cout << "\n=== Testing Feature Switches ===" << std::endl;

    // Move ordering and the transposition table change speed, not the score. That holds
    // only without selective search, which skips moves based on what it has seen so far.
    const char* fens[] = {
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
    };
    for (const char* fen : fens) {
        Board board;
        board.load_fen(fen);
        Engine full{SearchConfig{.use_selective_search = false}};
        Engine plain{SearchConfig{.use_transposition_table = false, .use_selective_search = false}};
        const SearchResult a = full.find_best_move(board, {.depth = 3});
        const SearchResult b = plain.find_best_move(board, {.depth = 3});
        std::cout << a.score << " in " << a.nodes_searched << " nodes, " << b.score << " in "
                  << b.nodes_searched << " nodes" << std::endl;
        assert(a.score == b.score);
    }

    Board board;
    Engine unordered{SearchConfig{.use_move_ordering = false, .use_selective_search = false}};
    Engine ordered{SearchConfig{.use_selective_search = false}};
    assert(unordered.find_best_move(board, {.depth = 3}).score == ordered.find_best_move(board, {.depth = 3}).score);
    Engine no_quiescence{SearchConfig{.use_quiescence_search = false}};
    assert(no_quiescence.find_best_move(board, {.depth = 2}).best_move);
}

void test_selective_search() {
    std::cout << "\n=== Testing Selective Search ===" << std::endl;

    // Same depth with far less work
    Board board;
    board.load_fen("r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3");
    Engine selective;
    Engine exhaustive{SearchConfig{.use_selective_search = false}};
    const uint64_t few = selective.find_best_move(board, {.depth = 6}).nodes_searched;
    const uint64_t many = exhaustive.find_best_move(board, {.depth = 6}).nodes_searched;
    std::cout << few << " nodes instead of " << many << std::endl;
    assert(few * 2 < many);

    // Zugzwang: Black loses only because it has to move, so passing must not be tried
    board.load_fen("3k4/3P4/4K3/8/8/8/8/8 b - - 0 1");  // 1...Kc7 2.Ke7 and queens
    assert(Engine().find_best_move(board, {.depth = 8}).score < -500);

    // Taking the last pawn is stalemate, which has to be noticed at the search horizon
    board.load_fen("7k/5p2/7K/8/8/8/8/5Q2 w - - 0 1");
    assert(Engine().find_best_move(board, {.depth = 1}).best_move->to_uci() != "f1f7");
}

void test_stop_token() {
    std::cout << "\n=== Testing Stop Token ===" << std::endl;

    // Unlike stop_search(), a token also stops a search that has not started yet
    std::stop_source source;
    source.request_stop();
    Board board;
    const SearchResult result = Engine().find_best_move(board, {.depth = MAX_DEPTH, .stop = source.get_token()});
    assert(result.best_move && result.depth == 0);
}

void test_limits() {
    std::cout << "\n=== Testing Limits ===" << std::endl;

    Board board;
    Engine engine;

    const auto start = std::chrono::steady_clock::now();
    const SearchResult timed = engine.find_best_move(board, {.time = 100ms});
    const auto elapsed = std::chrono::steady_clock::now() - start;
    assert(timed.best_move && timed.depth >= 1);
    assert(elapsed < 2s);  // generous: the machine may be busy

    const SearchResult both = engine.find_best_move(board, {.depth = 2, .time = 1h});
    assert(both.depth == 2);

    for (const int depth : {0, -1, MAX_DEPTH + 1, 300}) {
        bool thrown = false;
        try { (void)engine.find_best_move(board, {.depth = depth}); }
        catch (const std::invalid_argument&) { thrown = true; }
        assert(thrown);
    }

    // Counters start from zero for every search
    engine.clear_cache();
    const uint64_t first = engine.find_best_move(board, {.depth = 2}).nodes_searched;
    engine.clear_cache();
    assert(engine.find_best_move(board, {.depth = 2}).nodes_searched == first);
}

void test_target_time() {
    std::cout << "\n=== Testing Target Time ===" << std::endl;

    const auto elapsed = [](const char* fen, const SearchLimits& limits) {
        Board board;
        board.load_fen(fen);
        Engine engine;
        const auto start = std::chrono::steady_clock::now();
        const SearchResult result = engine.find_best_move(board, limits);
        assert(result.best_move && result.depth >= 1);
        return std::chrono::steady_clock::now() - start;
    };
    const char* middlegame = "r1bq1rk1/pp2bppp/2n1pn2/3p4/2PP4/2N2N2/PP2BPPP/R1BQ1RK1 w - - 0 9";

    // A single legal move needs no thought, and neither does a mate that was found
    assert(elapsed("7k/8/8/8/8/8/6q1/7K w - - 0 1", {.time = 20s, .target = 10s}) < 2s);
    assert(elapsed("6k1/5ppp/8/8/8/8/8/R3K3 w - - 0 1", {.time = 20s, .target = 10s}) < 2s);

    // Otherwise the target steers the time and the limit is never passed. The bounds
    // are generous because the machine may be busy.
    assert(elapsed(middlegame, {.time = 20s, .target = 200ms}) < 3s);
    assert(elapsed(middlegame, {.time = 100ms, .target = 10s}) < 2s);

    // A target alone does not make sense without a limit to go with it
    bool thrown = false;
    try { (void)elapsed(middlegame, {.target = 100ms}); }
    catch (const std::invalid_argument&) { thrown = true; }
    assert(thrown);
}

void test_stop() {
    std::cout << "\n=== Testing Stop ===" << std::endl;

    Board board;
    Engine engine;
    // Stop from another thread, once the search is known to be running.
    std::thread stopper;
    engine.set_progress_callback([&](int, uint64_t) {
        if (!stopper.joinable()) stopper = std::thread([&] { engine.stop_search(); });
    });
    const SearchResult result = engine.find_best_move(board, {.depth = MAX_DEPTH});
    stopper.join();
    assert(result.best_move && result.depth < MAX_DEPTH);
}

void test_callbacks() {
    std::cout << "\n=== Testing Callbacks ===" << std::endl;

    Board board;
    std::vector<int> from_config, from_setter;
    SearchConfig config;
    config.on_iteration_complete = [&](const SearchResult& r) { from_config.push_back(r.depth); };

    Engine engine;
    engine.set_progress_callback([&](const int depth, uint64_t) { from_setter.push_back(depth); });
    engine.set_config(config);  // must not drop the progress callback
    (void)engine.find_best_move(board, {.depth = 3});
    assert((from_config == std::vector{1, 2, 3}));
    assert(from_setter == from_config);
}

void test_analysis() {
    std::cout << "\n=== Testing Analysis ===" << std::endl;

    Board board;
    board.load_fen("r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3");
    MoveList legal;
    board.generate_moves(legal);

    Engine engine{SearchConfig{.use_selective_search = false}};
    const Engine::Analysis analysis = engine.analyze(board, 3);
    assert(analysis.depth == 3);
    assert(analysis.move_scores.size() == legal.size());
    assert(analysis.move_scores.front().first == analysis.best_move);
    assert(analysis.move_scores.front().second == analysis.score);
    for (size_t i = 1; i < analysis.move_scores.size(); ++i)
        assert(analysis.move_scores[i - 1].second >= analysis.move_scores[i].second);

    // Each score is the real one: it matches searching the position after the move.
    for (const auto& [move, score] : analysis.move_scores) {
        Board next = board;
        next.make_move(move);
        Engine fresh{SearchConfig{.use_selective_search = false}};
        assert(score == -fresh.find_best_move(next, {.depth = 2}).score);
    }

    const std::vector<Move> pv = engine.get_principal_variation(board, 3);
    assert(pv.size() == 3 && analysis.pv.size() == 3);
    for (const Move move : pv) board.make_move(move);  // throws if illegal
}

void test_engine_api() {
    std::cout << "\n=== Testing Engine API ===" << std::endl;

    static_assert(std::is_nothrow_move_constructible_v<Engine>);

    Engine engine;
    engine.set_tt_size(1);
    assert(engine.get_config().tt_size_mb == 1);
    for (const int mb : {0, -5}) {
        bool thrown = false;
        try { engine.set_tt_size(mb); } catch (const std::invalid_argument&) { thrown = true; }
        assert(thrown);
    }

    Board board;
    board.load_fen("4k3/8/8/3q4/4P3/8/8/4K3 b - - 0 1");
    assert(engine.evaluate(board) == Evaluator().evaluate(board));
    assert(engine.evaluate(board) > 0);  // Black to move and winning
    assert(engine.get_ranked_moves(board)[0].is_capture());

    // The library must not write to the application's output.
    std::ostringstream captured;
    std::streambuf* old = std::cout.rdbuf(captured.rdbuf());
    (void)engine.find_best_move(board, {.depth = 2, .time = 1s});
    std::cout.rdbuf(old);
    assert(captured.str().empty());

    Engine moved = std::move(engine);
    assert(moved.find_best_move(board, {.depth = 1}).best_move);
}

int main() {
    try {
        test_finds_tactics();
        test_plays_legal_moves();
        test_mate_scores();
        test_finished_games();
        test_draw_detection();
        test_features_agree();
        test_selective_search();
        test_limits();
        test_stop_token();
        test_target_time();
        test_stop();
        test_callbacks();
        test_analysis();
        test_engine_api();
        std::cout << "\nAll search tests passed" << std::endl;
        return 0;
    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
}
