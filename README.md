# chess++

A chess engine and library in C++23, with a graphical board to play on. No dependencies
for the engine and library; the board uses Dear ImGui.

![The board, ready for a game against the engine](gui/assets/screenshot.png)

- **Library:** legal moves, FEN, UCI move notation, draws, undo and evaluation behind a small API
- **Engine:** speaks UCI, so it works with any chess GUI
- **Board:** play the engine, or watch two versions play each other
- **Tools:** play matches between versions, and tune the evaluation from the engine's own games

## Quick start

You need a C++23 compiler and [Forge](https://github.com/bantunesfranco/forge-build)
(`cargo install forge-build`). The board also needs CMake, OpenGL and the X11 development
packages, and downloads its libraries on the first build.

```sh
forge build -p release                       # library, engine and tools
forge -m gui/project.toml run -p release     # the board
```

With Clang, add `--toolchain clang.toml`; the engine is about 10% faster then.

The release profile optimizes for the CPU it is built on, so the programs may not run on
older ones. The board and `chess-match` need Linux or another POSIX system.

## Playing

In the board, choose a human or an engine for each side. It shows the evaluation, search
depth and expected line, and lets you take back moves, review the game or start from a FEN.
To keep an engine version as an opponent, copy `build/release/bin/chess-uci` into a folder
called `engines/` under a name of your choice. Other UCI engines work there as well, or a link
to them. If an engine can limit its strength, as Stockfish can, a slider sets its Elo.

To use another chess GUI, add `build/release/bin/chess-uci` to it as a UCI engine. It also
works from a terminal:

```sh
printf 'position startpos moves e2e4\ngo depth 12\n' | build/release/bin/chess-uci
```

## Using the library

```cpp
#include <chess.hpp>
#include <iostream>

int main() {
    using namespace std::chrono_literals;

    chess::Board board;                                // starting position
    board.make_move(chess::Move::from_uci("e2e4"));    // throws if the move is illegal

    chess::Engine engine;
    const auto result = engine.find_best_move(board, {.time = 500ms});   // or {.depth = 10}
    if (result.best_move) {                            // empty when the game is over
        std::cout << result.best_move->to_uci() << ' ' << result.score << '\n';
        board.make_move(*result.best_move);
    }
}
```

Scores are in centipawns, from the perspective of the side to move. `forge install
--prefix DIR` installs the library, headers, programs and a pkg-config file. The headers
in `include/` are the public API; everything in `src/internal/` may change. More in the
[API design](design/chess_library_api.md).

## How the engine works

It searches on a single thread with iterative deepening and alpha-beta pruning, helped by
a transposition table, null move and late move pruning, exchange evaluation and move
ordering that learns during the game. The evaluation covers material, piece placement,
pawn structure, mobility, threats and king safety. Its weights are not hand-made: they are
fitted to about a million positions from its own games.

Every change has to prove itself in a match against the version before it. The results,
including ideas that did not work, are in [design/match_results.md](design/match_results.md).

## Development

```sh
forge test                             # library and engine
forge -m gui/project.toml test         # the board, without a window
build/release/bin/chess-match          # shows how to play a match between two versions
build/release/bin/chess-tune           # shows how to tune the evaluation
```

The tests compare move generation with published counts (perft) and include the
[Bratko-Kopec test](https://www.chessprogramming.org/Bratko-Kopec_Test).

| Folder | Contents |
|---|---|
| `include/` | Public API |
| `src/` | Library and engine |
| `gui/` | The board, with its own manifest |
| `tools/` | Matches and tuning |
| `tests/` | `unit/` uses the public API, `internal/` tests the parts behind it |
| `design/` | Design notes and match results |

## License

[MIT](LICENSE). The chess pieces are by Colin M. L. Burnett and used under the
[BSD license](gui/assets/pieces/LICENSE).
