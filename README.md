# chess++
A small and efficient C++ chess library

## Building

The project builds with [Forge](https://github.com/bantunesfranco/forge-build)
(`cargo install forge-build`) and a C++23 compiler.

```sh
forge build                  # library and demo, debug profile
forge build -p release       # optimized for this machine's CPU
forge run chess-demo         # run the demo
forge run chess-uci          # the engine, for chess GUIs
forge test                   # build and run the tests
forge install --prefix DIR   # library, headers, programs and pkg-config file
```

## Usage

```cpp
#include <chess.hpp>

chess::Board board;                                // starting position
board.make_move(chess::Move::from_uci("e2e4"));    // throws if the move is illegal

chess::Engine engine;
auto result = engine.find_best_move(board, {.depth = 6});   // or {.time = 500ms}
if (result.best_move)                              // empty when the game is over
    board.make_move(*result.best_move);
```

Scores are in centipawns from the perspective of the side to move. Headers in
`include/` are the public API; everything in `src/internal/` can change freely.

## Playing against it

`chess-uci` speaks UCI, so any chess GUI can run it: build with `forge build -p release`
and add `build/release/bin/chess-uci` as an engine. Match results between versions are in
[design/match_results.md](design/match_results.md), with instructions for running more.
