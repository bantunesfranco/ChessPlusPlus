#pragma once

#include <cstdint>
#include <cstdio>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <sys/types.h>

#include "chess/types.hpp"

/// What an engine last said about the position it is thinking about
struct EngineInfo {
    int depth = 0;
    chess::Score score = 0;  // from the perspective of the side to move
    uint64_t nodes = 0;
    uint64_t nodes_per_second = 0;
    std::vector<std::string> line;  // UCI moves
};

/// The playing strengths an engine can be limited to
struct EloRange {
    int min = 0;
    int max = 0;
};

/// A UCI engine in its own process. Nothing here waits for it: a thread listens, and the
/// window asks for news every frame.
class UciEngine {
public:
    /// If the program cannot be run, error() says so
    explicit UciEngine(const std::string& path);
    ~UciEngine();

    UciEngine(const UciEngine&) = delete;
    UciEngine& operator=(const UciEngine&) = delete;

    /// Start thinking, given a UCI position command. Forgets any search still running.
    void think(const std::string& position, int milliseconds);

    /// Forget the current search: its move will not be reported
    void cancel();

    void new_game();

    /// Empty if the engine cannot limit its strength, or has not said so yet
    [[nodiscard]] std::optional<EloRange> elo_range() const;

    /// Play at this strength from the next search on, or at full strength without one.
    /// Only for engines with an elo_range().
    void limit_elo(std::optional<int> elo);

    [[nodiscard]] bool thinking() const;

    /// The chosen move, once
    [[nodiscard]] std::optional<std::string> take_move();

    [[nodiscard]] EngineInfo info() const;
    [[nodiscard]] std::string error() const;

private:
    std::string path;
    pid_t pid = -1;
    FILE* to_engine = nullptr;
    FILE* from_engine = nullptr;

    mutable std::mutex mutex;  // guards everything below
    bool searching = false;
    int cancelled = 0;         // answers still to come from cancelled searches
    std::optional<std::string> move;
    EngineInfo latest;
    std::string problem;
    std::optional<EloRange> offered_elo;
    std::optional<int> wanted_elo, current_elo;  // nothing for full strength

    std::thread listener;

    void send(const std::string& command);
    void cancel_locked();
    void listen();
    void handle(const std::string& line);
};
