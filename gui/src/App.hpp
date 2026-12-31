#pragma once

#include <array>
#include <chrono>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "imgui.h"

#include "Game.hpp"
#include "Pieces.hpp"
#include "UciEngine.hpp"

/// Everything inside the window: decides whose turn it is to think and draws one frame
class App {
public:
    /// Engines are the programs to choose from
    App(Pieces& pieces, std::vector<std::filesystem::path> engines);

    /// Apply engine moves and start engines that are due. Call between frames.
    void update();
    void draw();

private:
    using Clock = std::chrono::steady_clock;

    struct Player {
        int engine_index = -1;  // -1 is a human
        std::unique_ptr<UciEngine> engine;
        std::optional<int> elo; // strength the engine is limited to
        int thought_at = 0;     // ply of the position its last search was about
    };

    Pieces& pieces;
    std::vector<std::filesystem::path> engines;

    Game game;
    std::array<Player, 2> players;  // by chess::Color
    int think_ms = 500;
    int pause_ms = 300;      // shortest time between two moves, so that they can be followed
    bool paused = false;
    bool step = false;       // play one engine move although paused
    bool flipped = false;
    int text_size = 18;
    Clock::time_point last_move_time = Clock::now();
    std::string message;     // last problem, shown until the next action

    std::optional<chess::Square> selected;
    bool dragging = false;
    chess::Move promotion;   // waiting for the player to choose a piece
    bool ask_promotion = false;
    bool end_announced = false;  // the end of a game is announced once
    std::string fen_input;
    int moves_shown = 0;     // to scroll the move list when it grows

    // Control
    [[nodiscard]] Player& player(chess::Color color) { return players[(int)color]; }
    [[nodiscard]] bool human_can_move() const;
    void choose_player(chess::Color color, int engine_index);
    void cancel_engines();
    void start_game(const std::string& fen);
    void undo();
    /// Returns whether there was such a move
    bool try_move(chess::Square from, chess::Square to);
    void play(chess::Move move);

    // Drawing
    void draw_board(float size);
    void draw_evaluation_bar(float height);
    void draw_promotion_choice();
    void draw_game_over(ImVec2 center);
    void draw_strength(chess::Color color);
    void draw_players();
    void draw_controls();
    void draw_engine_view();
    void draw_moves();
    void draw_position();
    void handle_keys();
    [[nodiscard]] std::string engine_name(int index) const;
    [[nodiscard]] std::string outcome() const;
    [[nodiscard]] std::optional<chess::Score> white_score() const;
};
