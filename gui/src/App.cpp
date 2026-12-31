#include "App.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

#include "misc/cpp/imgui_stdlib.h"

using namespace chess;

namespace {

constexpr ImU32 LIGHT_SQUARE = IM_COL32(238, 216, 181, 255);
constexpr ImU32 DARK_SQUARE = IM_COL32(178, 134, 98, 255);
constexpr ImU32 LAST_MOVE = IM_COL32(205, 210, 60, 120);
constexpr ImU32 SELECTED = IM_COL32(80, 150, 70, 150);
constexpr ImU32 CHECK = IM_COL32(220, 40, 30, 150);
constexpr ImU32 TARGET = IM_COL32(30, 80, 30, 110);

const char* color_name(const Color color) { return color == Color::WHITE ? "White" : "Black"; }

std::string score_text(const Score white_score) {
    if (std::abs(white_score) == CHECKMATE) return white_score > 0 ? "1-0" : "0-1";
    if (is_mate(white_score)) return std::format("{}M{}", white_score > 0 ? "+" : "-", mate_distance(white_score));
    return std::format("{:+.2f}", white_score / 100.0);
}

/// Score as an expected result for White, from 0 to 1. Small advantages matter most.
float score_share(const Score white_score) {
    return 1.0f / (1.0f + std::exp(-(float)white_score / 250.0f));
}

std::string count_text(const uint64_t n) {
    if (n >= 1'000'000) return std::format("{:.1f}M", n / 1e6);
    if (n >= 1'000) return std::format("{:.0f}k", n / 1e3);
    return std::to_string(n);
}

}  // namespace

App::App(Pieces& pieces, std::vector<std::filesystem::path> engines)
    : pieces(pieces), engines(std::move(engines)) {
    if (this->engines.empty())
        message = "No engine found. Build one with: forge build -p release";
    else
        choose_player(Color::BLACK, 0);
}

// ============================================================================
// Control
// ============================================================================

bool App::human_can_move() const {
    const Board& board = game.viewed();
    return players[(int)board.side_to_move()].engine_index < 0 && !board.is_game_over();
}

void App::choose_player(const Color color, const int engine_index) {
    Player& chosen = player(color);
    chosen.engine_index = engine_index;
    chosen.engine = engine_index < 0 ? nullptr : std::make_unique<UciEngine>(engines[engine_index].string());
    chosen.elo.reset();
    message.clear();
}

void App::cancel_engines() {
    for (Player& p : players)
        if (p.engine) p.engine->cancel();
}

void App::start_game(const std::string& fen) {
    try {
        if (fen.empty()) game.new_game();
        else game.load_fen(fen);
    } catch (const std::invalid_argument& e) {
        message = e.what();
        return;
    }
    for (Player& p : players)
        if (p.engine) p.engine->new_game();
    selected.reset();
    message.clear();
    last_move_time = Clock::now();
}

void App::undo() {
    cancel_engines();
    // Against an engine, take back its answer as well so that it is the human's turn
    game.undo(1);
    const bool against_engine = (players[0].engine_index < 0) != (players[1].engine_index < 0);
    if (against_engine && player(game.latest().side_to_move()).engine) game.undo(1);
    if (player(game.latest().side_to_move()).engine) paused = true;  // or it would just play again
    selected.reset();
}

void App::play(const Move move) {
    cancel_engines();
    game.play_from_view(move);
    selected.reset();
    message.clear();
    last_move_time = Clock::now();
}

bool App::try_move(const Square from, const Square to) {
    const std::vector<Move> moves = moves_between(game.viewed(), from, to);
    if (moves.empty()) return false;
    if (moves.front().is_promotion()) {
        promotion = moves.front();
        ask_promotion = true;
    } else {
        play(moves.front());
    }
    return true;
}

void App::update() {
    // ImGui undoes changes made while a frame is being drawn
    ImGui::GetStyle().FontSizeBase = (float)text_size;

    const Color side = game.latest().side_to_move();
    Player& mover = player(side);
    if (!mover.engine) return;

    if (const std::string error = mover.engine->error(); !error.empty()) {
        message = error;
        choose_player(side, -1);
        message = error;
        return;
    }
    const auto since_move = Clock::now() - last_move_time;
    if (mover.engine->thinking() || since_move < std::chrono::milliseconds(pause_ms)) return;

    if (const auto answer = mover.engine->take_move()) {
        step = false;
        try {
            const Score score = mover.engine->info().score;
            game.append(Move::from_uci(*answer), side == Color::WHITE ? score : -score);
            last_move_time = Clock::now();
        } catch (const std::invalid_argument& e) {
            message = engine_name(mover.engine_index) + ": " + e.what();
            paused = true;
        }
        return;
    }
    if ((paused && !step) || game.latest().is_game_over()) return;
    mover.thought_at = game.last_ply();
    mover.engine->think(game.uci_position(), think_ms);
}

// ============================================================================
// Board
// ============================================================================

void App::draw_board(const float size) {
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float cell = std::floor(size / 8);
    const Board& board = game.viewed();
    pieces.set_size((int)std::lround(cell * ImGui::GetIO().DisplayFramebufferScale.x));

    const auto corner = [&](const Square sq) {
        const int column = flipped ? 7 - square_file(sq) : square_file(sq);
        const int row = flipped ? square_rank(sq) : 7 - square_rank(sq);
        return ImVec2(origin.x + column * cell, origin.y + row * cell);
    };
    const auto square_at = [&](const ImVec2 point) -> std::optional<Square> {
        const int column = (int)std::floor((point.x - origin.x) / cell);
        const int row = (int)std::floor((point.y - origin.y) / cell);
        if (column < 0 || column > 7 || row < 0 || row > 7) return std::nullopt;
        return flipped ? make_square(7 - column, row) : make_square(column, 7 - row);
    };
    const auto fill = [&](const Square sq, const ImU32 color) {
        const ImVec2 at = corner(sq);
        draw->AddRectFilled(at, {at.x + cell, at.y + cell}, color);
    };
    const auto draw_piece = [&](const Piece piece, const ImVec2 at) {
        draw->AddImage(pieces.texture(piece), at, {at.x + cell, at.y + cell});
    };

    // Input first, so that this frame already shows what it did
    ImGui::InvisibleButton("board", {cell * 8, cell * 8});
    const std::optional<Square> mouse = square_at(ImGui::GetIO().MousePos);
    const auto own_piece = [&](const Square sq) {
        const Piece piece = board.piece_at(sq);
        return piece != Piece::NONE && get_piece_color(piece) == board.side_to_move();
    };
    if (!human_can_move()) {
        selected.reset();
        dragging = false;
    } else if (ImGui::IsItemClicked() && mouse) {
        // Try the move first: clicking the own rook with the king selected castles
        const std::optional<Square> from = std::exchange(selected, std::nullopt);
        if (!(from && try_move(*from, *mouse)) && own_piece(*mouse)) {
            selected = *mouse;
            dragging = true;
        }
    } else if (dragging && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        dragging = false;
        // Letting go on the same square leaves the piece selected for a second click
        if (selected && mouse && *mouse != *selected) {
            const Square from = *selected;
            selected.reset();
            try_move(from, *mouse);
        }
    }

    // A move may have changed the position, so look it up again
    const Board& shown = game.viewed();
    for (int i = 0; i < 64; ++i) {
        const auto sq = (Square)i;
        fill(sq, (square_file(sq) + square_rank(sq)) % 2 ? LIGHT_SQUARE : DARK_SQUARE);
    }
    if (game.viewed_ply() > 0) {
        const Move last = game.moves()[game.viewed_ply() - 1].move;
        fill(last.from(), LAST_MOVE);
        fill(last.to(), LAST_MOVE);
    }
    if (shown.is_in_check()) fill(shown.pieces_of_type(shown.side_to_move(), PieceType::KING).front(), CHECK);
    if (selected) fill(*selected, SELECTED);

    // Coordinates in the corners of the edge squares
    for (int i = 0; i < 8; ++i) {
        const Square file_square = make_square(i, flipped ? 7 : 0);
        const Square rank_square = make_square(flipped ? 7 : 0, i);
        const auto text_color = [](const Square sq) {
            return (square_file(sq) + square_rank(sq)) % 2 ? DARK_SQUARE : LIGHT_SQUARE;
        };
        const char file[] = {(char)('a' + i), 0}, rank[] = {(char)('1' + i), 0};
        const ImVec2 f = corner(file_square), r = corner(rank_square), text = ImGui::CalcTextSize(file);
        draw->AddText({f.x + cell - text.x - 3, f.y + cell - text.y - 1}, text_color(file_square), file);
        draw->AddText({r.x + 3, r.y + 1}, text_color(rank_square), rank);
    }

    for (int i = 0; i < 64; ++i) {
        const auto sq = (Square)i;
        const Piece piece = shown.piece_at(sq);
        if (piece != Piece::NONE && !(dragging && selected == sq)) draw_piece(piece, corner(sq));
    }

    if (selected) {
        MoveList moves;
        shown.generate_moves(moves);
        for (const Move move : moves) {
            if (move.from() != *selected) continue;
            const ImVec2 at = corner(move.to()), center = {at.x + cell / 2, at.y + cell / 2};
            if (move.is_capture()) draw->AddCircle(center, cell * 0.44f, TARGET, 0, cell * 0.08f);
            else draw->AddCircleFilled(center, cell * 0.15f, TARGET);
        }
        if (dragging) {
            const ImVec2 at = ImGui::GetIO().MousePos;
            draw_piece(shown.piece_at(*selected), {at.x - cell / 2, at.y - cell / 2});
        }
    }
}

std::optional<Score> App::white_score() const {
    // A finished game needs no opinion
    if (const auto result = game.viewed().game_result())
        return *result == 0.5 ? 0 : *result == 1.0 ? CHECKMATE : -CHECKMATE;

    // While an engine thinks about the position on the board, its opinion is the newest
    if (game.at_end()) {
        const Color side = game.latest().side_to_move();
        if (const auto& engine = players[(int)side].engine; engine && engine->thinking()) {
            if (const EngineInfo info = engine->info(); info.depth > 0)
                return side == Color::WHITE ? info.score : -info.score;
        }
    }
    for (int ply = game.viewed_ply(); ply > 0; --ply)
        if (const auto score = game.moves()[ply - 1].white_score) return score;
    return std::nullopt;
}

void App::draw_evaluation_bar(const float height) {
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetFontSize() * 1.6f;
    const std::optional<Score> score = white_score();

    const float white = height * score_share(score.value_or(0));
    const float split = flipped ? at.y + white : at.y + height - white;
    ImDrawList* draw = ImGui::GetWindowDrawList();
    constexpr ImU32 WHITE = IM_COL32(235, 235, 235, 255), BLACK = IM_COL32(45, 45, 45, 255);
    draw->AddRectFilled(at, {at.x + width, split}, flipped ? WHITE : BLACK);
    draw->AddRectFilled({at.x, split}, {at.x + width, at.y + height}, flipped ? BLACK : WHITE);
    ImGui::Dummy({width, height});
    if (score) ImGui::SetItemTooltip("%s, seen from White", score_text(*score).c_str());
}

void App::draw_promotion_choice() {
    if (ask_promotion) {
        ImGui::OpenPopup("Promote to");
        ask_promotion = false;
    }
    if (!ImGui::BeginPopupModal("Promote to", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    const float size = ImGui::GetFontSize() * 3.5f;
    for (const PieceType type : {PieceType::QUEEN, PieceType::ROOK, PieceType::BISHOP, PieceType::KNIGHT}) {
        const Piece piece = make_piece(game.viewed().side_to_move(), type);
        ImGui::PushID((int)type);
        if (ImGui::ImageButton("piece", pieces.texture(piece), {size, size}, {0, 0}, {1, 1}, {0.7f, 0.6f, 0.5f, 1})) {
            play(Move(promotion.from(), promotion.to(), MoveFlag::PROMOTION, type));
            ImGui::CloseCurrentPopup();
        }
        ImGui::PopID();
        ImGui::SameLine();
    }
    ImGui::NewLine();
    if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

/// How the finished game went, from the human's point of view if there is just one
std::string App::outcome() const {
    const double result = game.latest().game_result().value_or(0.5);
    if (result == 0.5) return "Draw";
    const Color winner = result == 1.0 ? Color::WHITE : Color::BLACK;
    const bool human_won = players[(int)winner].engine_index < 0;
    const bool human_lost = players[(int)opposite(winner)].engine_index < 0;
    if (human_won && !human_lost) return "You win!";
    if (human_lost && !human_won) return "You lose";
    return std::format("{} wins", color_name(winner));
}

void App::draw_game_over(const ImVec2 center) {
    const std::string result = game.result();
    if (result.empty()) {
        end_announced = false;  // a new game, or the last move was taken back
    } else if (!end_announced) {
        end_announced = true;
        ImGui::OpenPopup("Game over");
    }

    // Beside the board and barely dimmed, because the final position is worth seeing
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, {0.5f, 0.5f});
    ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, {0, 0, 0, 0.25f});
    if (ImGui::BeginPopupModal("Game over", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.8f);
        ImGui::TextUnformatted(outcome().c_str());
        ImGui::PopFont();
        ImGui::TextUnformatted(result.c_str());
        for (const Color color : {Color::WHITE, Color::BLACK})
            ImGui::TextDisabled("%s: %s", color_name(color), engine_name(players[(int)color].engine_index).c_str());
        const int moves = (game.last_ply() + 1) / 2;
        ImGui::TextDisabled("%d %s", moves, moves == 1 ? "move" : "moves");
        ImGui::Spacing();

        if (ImGui::Button("New game")) {
            start_game("");
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Review") || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::PopStyleColor();
}

// ============================================================================
// Side Panel
// ============================================================================

std::string App::engine_name(const int index) const {
    if (index < 0) return "Human";
    // Programs called chess-uci differ only in where they are
    const std::filesystem::path& path = engines[index];
    if (path.filename() != "chess-uci") return path.filename().string();
    return "Current (" + path.parent_path().parent_path().filename().string() + ")";
}

void App::draw_strength(const Color color) {
    Player& limited = player(color);
    const std::optional<EloRange> range = limited.engine ? limited.engine->elo_range() : std::nullopt;
    if (!range) return;

    // One step past the strongest level stands for no limit
    const int unlimited = range->max + 1;
    int elo = limited.elo.value_or(unlimited);
    const std::string label = std::format("{} Elo", color_name(color));
    if (ImGui::SliderInt(label.c_str(), &elo, range->min, unlimited, elo == unlimited ? "full strength" : "%d",
                         ImGuiSliderFlags_AlwaysClamp)) {
        limited.elo = elo == unlimited ? std::nullopt : std::optional(elo);
        limited.engine->limit_elo(limited.elo);
    }
    ImGui::SetItemTooltip("From the engine's next move on. All the way to the right is full strength.");
}

void App::draw_players() {
    ImGui::SeparatorText("Players");
    for (const Color color : {Color::WHITE, Color::BLACK}) {
        const int current = player(color).engine_index;
        if (ImGui::BeginCombo(color_name(color), engine_name(current).c_str())) {
            for (int i = -1; i < (int)engines.size(); ++i) {
                ImGui::PushID(i);
                if (ImGui::Selectable(engine_name(i).c_str(), i == current) && i != current) choose_player(color, i);
                if (i >= 0) ImGui::SetItemTooltip("%s", engines[i].c_str());
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        draw_strength(color);
    }
    ImGui::SliderInt("Thinking time", &think_ms, 10, 10000, "%d ms", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderInt("Slowest pace", &pause_ms, 0, 3000, "%d ms", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SetItemTooltip("Shortest time between two moves, so that engine games can be followed");
    if (ImGui::InputInt("Text size", &text_size)) text_size = std::clamp(text_size, 12, 32);
}

void App::draw_controls() {
    ImGui::SeparatorText("Game");
    if (ImGui::Button("New")) start_game("");
    ImGui::SameLine();
    ImGui::BeginDisabled(game.last_ply() == 0);
    if (ImGui::Button("Undo")) undo();
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Flip")) flipped = !flipped;

    if (players[0].engine || players[1].engine) {
        ImGui::SameLine();
        if (ImGui::Button(paused ? "Resume" : "Pause")) {
            paused = !paused;
            step = false;
            if (paused) cancel_engines();
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(!paused || !player(game.latest().side_to_move()).engine);
        if (ImGui::Button("Step")) step = true;
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("Play one engine move");
    }

    const std::string result = game.result();
    if (!result.empty()) ImGui::TextUnformatted(result.c_str());
    else ImGui::Text("%s to move%s", color_name(game.latest().side_to_move()), paused ? " (paused)" : "");
    if (!message.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, {1.0f, 0.5f, 0.4f, 1.0f});
        ImGui::TextWrapped("%s", message.c_str());
        ImGui::PopStyleColor();
    }
}

void App::draw_engine_view() {
    for (const Color color : {Color::WHITE, Color::BLACK}) {
        const Player& shown = player(color);
        if (!shown.engine) continue;
        ImGui::SeparatorText(std::format("{}: {}", color_name(color), engine_name(shown.engine_index)).c_str());

        // The line starts where the engine last thought, which may have been undone since
        const EngineInfo info = shown.engine->info();
        std::string line;
        if (info.depth > 0 && shown.thought_at <= game.last_ply())
            line = line_to_san(game.at(shown.thought_at), info.line);
        const Score score = color == Color::WHITE ? info.score : -info.score;
        if (info.depth > 0)
            ImGui::Text("%s   depth %d   %s positions   %s/s", score_text(score).c_str(), info.depth,
                        count_text(info.nodes).c_str(), count_text(info.nodes_per_second).c_str());
        else
            ImGui::TextDisabled(shown.engine->thinking() ? "thinking" : "waiting");
        // Always two lines high, so that the panel below does not jump
        ImGui::BeginChild(ImGui::GetID((int)color), {0, ImGui::GetTextLineHeightWithSpacing() * 2});
        ImGui::TextWrapped("%s", line.c_str());
        ImGui::EndChild();
    }
}

void App::draw_moves() {
    ImGui::SeparatorText("Moves");
    if (ImGui::ArrowButton("previous", ImGuiDir_Left)) game.view(game.viewed_ply() - 1);
    ImGui::SetItemTooltip("Left arrow key");
    ImGui::SameLine();
    if (ImGui::ArrowButton("next", ImGuiDir_Right)) game.view(game.viewed_ply() + 1);
    ImGui::SetItemTooltip("Right arrow key");
    ImGui::SameLine();
    ImGui::BeginDisabled(game.at_end());
    if (ImGui::Button("Latest")) game.view(game.last_ply());
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::Text("%d of %d", game.viewed_ply(), game.last_ply());

    // Evaluation over the whole game, seen from White. Click to go there.
    std::vector<float> scores;
    float previous = 0.5f;
    for (const Game::Entry& entry : game.moves()) {
        if (entry.white_score) previous = score_share(*entry.white_score);
        scores.push_back(previous);
    }
    if (scores.size() > 1) {
        const float width = ImGui::GetContentRegionAvail().x;
        ImGui::PlotLines("##scores", scores.data(), (int)scores.size(), 0, nullptr, 0.0f, 1.0f,
                         {width, ImGui::GetFontSize() * 3});
        if (ImGui::IsItemHovered() && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            const float at = (ImGui::GetIO().MousePos.x - ImGui::GetItemRectMin().x) / width;
            game.view((int)std::lround(at * game.last_ply()));
        }
    }

    const float position_height = ImGui::GetFrameHeightWithSpacing() * 3.2f;
    const float height = std::max(ImGui::GetContentRegionAvail().y - position_height, ImGui::GetFontSize() * 5);
    if (ImGui::BeginTable("moves", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY, {0, height})) {
        ImGui::TableSetupColumn("number", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 2.2f);
        ImGui::TableSetupColumn("white");
        ImGui::TableSetupColumn("black");
        const bool black_first = game.start().side_to_move() == Color::BLACK;
        for (int ply = 1; ply <= game.last_ply(); ++ply) {
            const int half = ply - 1 + black_first;  // counted from White's move in the first row
            if (half % 2 == 0 || ply == 1) {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextDisabled("%d.", game.start().fullmove_number() + half / 2);
            }
            ImGui::TableSetColumnIndex(1 + half % 2);
            const Game::Entry& entry = game.moves()[ply - 1];
            ImGui::PushID(ply);
            if (ImGui::Selectable(entry.san.c_str(), ply == game.viewed_ply())) game.view(ply);
            if (entry.white_score) ImGui::SetItemTooltip("%s", score_text(*entry.white_score).c_str());
            ImGui::PopID();
        }
        if (moves_shown != game.last_ply() && game.at_end()) ImGui::SetScrollHereY(1.0f);
        moves_shown = game.last_ply();
        ImGui::EndTable();
    }
}

void App::draw_position() {
    ImGui::SeparatorText("Position");
    ImGui::SetNextItemWidth(-1);
    const bool entered = ImGui::InputTextWithHint("##fen", "FEN to start from", &fen_input, ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::BeginDisabled(fen_input.empty());
    if (ImGui::Button("Load") || (entered && !fen_input.empty())) start_game(fen_input);
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Copy current FEN")) {
        fen_input = game.viewed().to_fen();
        ImGui::SetClipboardText(fen_input.c_str());
    }
}

void App::handle_keys() {
    if (ImGui::GetIO().WantTextInput) return;
    if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) game.view(game.viewed_ply() - 1);
    if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) game.view(game.viewed_ply() + 1);
    if (ImGui::IsKeyPressed(ImGuiKey_Home)) game.view(0);
    if (ImGui::IsKeyPressed(ImGuiKey_End)) game.view(game.last_ply());
}

void App::draw() {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::Begin("chess++", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                         ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
    handle_keys();

    // The board takes the height of the window, but leaves room for the panel
    const float panel = ImGui::GetFontSize() * 24;
    const ImVec2 space = ImGui::GetContentRegionAvail();
    const float bar = ImGui::GetFontSize() * 1.6f + ImGui::GetStyle().ItemSpacing.x * 2;
    const float board = std::floor(std::max(std::min(space.y, space.x - panel - bar), 160.0f) / 8) * 8;
    draw_evaluation_bar(board);
    ImGui::SameLine();
    draw_board(board);
    draw_promotion_choice();

    ImGui::SameLine();
    const ImVec2 panel_at = ImGui::GetCursorScreenPos(), panel_size = ImGui::GetContentRegionAvail();
    ImGui::BeginChild("panel");
    ImGui::PushItemWidth(ImGui::GetFontSize() * 14);
    draw_players();
    draw_controls();
    draw_engine_view();
    draw_moves();
    draw_position();
    ImGui::PopItemWidth();
    ImGui::EndChild();
    draw_game_over({panel_at.x + panel_size.x / 2, panel_at.y + panel_size.y / 2});
    ImGui::End();
}
