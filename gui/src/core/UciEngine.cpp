#include "UciEngine.hpp"

#include <chrono>
#include <csignal>
#include <sstream>
#include <utility>

#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

using namespace std::chrono_literals;

UciEngine::UciEngine(const std::string& path) : path(path) {
    int to[2], from[2];  // close-on-exec, so that other engines do not inherit them
    if (pipe2(to, O_CLOEXEC) != 0) {
        problem = "Cannot create a pipe";
        return;
    }
    if (pipe2(from, O_CLOEXEC) != 0) {
        close(to[0]);
        close(to[1]);
        problem = "Cannot create a pipe";
        return;
    }
    pid = fork();
    if (pid == 0) {
        dup2(to[0], STDIN_FILENO);
        dup2(from[1], STDOUT_FILENO);
        execl(path.c_str(), path.c_str(), nullptr);
        _exit(127);
    }
    close(to[0]);
    close(from[1]);
    to_engine = fdopen(to[1], "w");
    from_engine = fdopen(from[0], "r");
    if (pid < 0) {
        problem = "Cannot start a process";
        return;
    }
    send("uci");
    listener = std::thread([this] { listen(); });
}

UciEngine::~UciEngine() {
    if (to_engine) {
        send("stop");
        send("quit");
        std::fclose(to_engine);
    }
    if (pid > 0) {
        // Give it a moment to leave by itself
        bool gone = false;
        for (int i = 0; i < 50 && !gone; ++i) {
            gone = waitpid(pid, nullptr, WNOHANG) != 0;
            if (!gone) std::this_thread::sleep_for(10ms);
        }
        if (!gone) {
            kill(pid, SIGKILL);
            waitpid(pid, nullptr, 0);
        }
    }
    if (listener.joinable()) listener.join();
    if (from_engine) std::fclose(from_engine);
}

void UciEngine::send(const std::string& command) {
    std::fputs((command + "\n").c_str(), to_engine);
    std::fflush(to_engine);
}

void UciEngine::cancel_locked() {
    if (searching) {
        ++cancelled;
        searching = false;
        send("stop");
    }
    move.reset();
}

void UciEngine::think(const std::string& position, const int milliseconds) {
    const std::lock_guard lock(mutex);
    if (!problem.empty()) return;
    cancel_locked();
    latest = {};
    searching = true;
    if (wanted_elo != current_elo) {
        send(std::string("setoption name UCI_LimitStrength value ") + (wanted_elo ? "true" : "false"));
        if (wanted_elo) send("setoption name UCI_Elo value " + std::to_string(*wanted_elo));
        current_elo = wanted_elo;
    }
    send(position);
    send("go movetime " + std::to_string(milliseconds));
}

void UciEngine::cancel() {
    const std::lock_guard lock(mutex);
    if (problem.empty()) cancel_locked();
}

void UciEngine::new_game() {
    const std::lock_guard lock(mutex);
    if (!problem.empty()) return;
    cancel_locked();
    latest = {};
    send("ucinewgame");
}

std::optional<EloRange> UciEngine::elo_range() const {
    const std::lock_guard lock(mutex);
    return offered_elo;
}

void UciEngine::limit_elo(const std::optional<int> elo) {
    const std::lock_guard lock(mutex);
    if (offered_elo) wanted_elo = elo;
}

bool UciEngine::thinking() const {
    const std::lock_guard lock(mutex);
    return searching;
}

std::optional<std::string> UciEngine::take_move() {
    const std::lock_guard lock(mutex);
    return std::exchange(move, std::nullopt);
}

EngineInfo UciEngine::info() const {
    const std::lock_guard lock(mutex);
    return latest;
}

std::string UciEngine::error() const {
    const std::lock_guard lock(mutex);
    return problem;
}

void UciEngine::listen() {
    std::string line;
    for (int c; (c = std::fgetc(from_engine)) != EOF;) {
        if (c != '\n') {
            if (c != '\r') line += (char)c;
            continue;
        }
        handle(line);
        line.clear();
    }
    const std::lock_guard lock(mutex);
    searching = false;
    problem = "The engine stopped or could not be started: " + path;
}

void UciEngine::handle(const std::string& line) {
    std::istringstream words(line);
    std::string word;
    words >> word;

    const std::lock_guard lock(mutex);
    if (word == "bestmove") {
        std::string answer;
        words >> answer;
        if (cancelled > 0) {
            --cancelled;
        } else if (searching) {
            searching = false;
            move = answer;
        }
        return;
    }
    if (word == "option") {  // such as: option name UCI_Elo type spin default 1320 min 1320 max 3190
        std::string name;
        EloRange range;
        words >> word >> name;
        while (words >> word) {
            if (word == "min") words >> range.min;
            else if (word == "max") words >> range.max;
        }
        if (name == "UCI_Elo" && range.min < range.max) offered_elo = range;
        return;
    }
    if (word != "info" || cancelled > 0 || !searching) return;

    EngineInfo info;
    bool has_score = false;
    while (words >> word) {
        if (word == "string") return;  // free text
        if (word == "depth") words >> info.depth;
        else if (word == "nodes") words >> info.nodes;
        else if (word == "nps") words >> info.nodes_per_second;
        else if (word == "score") {
            int value = 0;
            words >> word >> value;
            has_score = true;
            if (word == "mate") {
                // Plies until mate: ours comes on an odd one, the opponent's on an even one
                info.score = value > 0 ? chess::CHECKMATE - (2 * value - 1) : -(chess::CHECKMATE + 2 * value);
            } else {
                info.score = value;
            }
        } else if (word == "pv") {
            while (words >> word) info.line.push_back(word);
        }
    }
    if (has_score) latest = std::move(info);
}
