# Performance Notes

Measured on one thread of a Ryzen 7 9800X3D, with fixed-depth searches over eight positions.
None of the changes here may alter the number of positions searched, which makes them easy to
check. Time only the search: creating the transposition table takes long enough to blur the
comparison.

| Version | Positions per second |
|---|---|
| v14 with drawn endgames | 1.91 million |
| v15 | 2.54 million (+33%) |

**What v15 does differently:**

| Change | Gain, roughly |
|---|---|
| Keep the piece on every square, update only the parts of the hash that change, pass on whether a move gives check, and test for check only after moves that can expose the king | 20% |
| Large memory pages for the transposition table (Linux only) | 6% |
| Remember evaluations, keep both values of a square together, ready-made pawn masks, do not clear new move lists | 5% together |

**After v19:** another 5.5%, again with the same positions searched. Remembering what pawn
structures are worth and which pawns are passed gives 3 to 5%, keeping material and the
piece-square values up to date with every move about 2%.

**Where the time went before** (callgrind on v13, about 5,800 instructions per position):

| Part | Share |
|---|---|
| Evaluation | 34% |
| Search and choosing the next move | 25% |
| Making moves, hash included | 13% |
| Testing for check | 7% |
| Move generation | 7% |
| Exchange evaluation | 5% |

**Ideas for later:**

- Judge captures that may lose material only once their turn comes: 1%, for quite some code
- Try the move from the transposition table before generating the others. This changes the
  order of moves a little, so it needs a match

**Compiler:** built with Clang 21 and link-time optimization (`--toolchain clang.toml`), v19
with the changes above is 11% faster than with GCC 15.2, again with the same positions
searched. Clang without link-time optimization gives 5%, a recorded profile on top another 4%
(not used, since it needs a run of the engine for every build).

**What did not help:** link-time optimization (no difference) and profile-guided
optimization (7% slower) with GCC 15.2.
