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

**After v20**, first step: another 7%, again with the same positions searched. Whether a move
gives check is now known before it is played, so that moves to be skipped are not played at all
(3 to 4%). A piece moves in one step instead of being taken off and put back, and what followed
well on the last two moves is looked up once per position (3 to 4% together).

Second step: another 5 to 11%. Once a quiet move is skipped, all quiet moves after it would be
as well, unless they give check. They are now dropped together instead of being chosen one by one.
This showed that the capture search read a leftover note about the move played before, which had
nothing to do with its position; it is now cleared. That changes the search slightly (about 1%
more positions at depth 11). With the note cleared in both, the versions with and without
dropping search the same 47,045,632 positions at depth 13.

Third step: another 4.5%, with exactly the same positions searched (47,045,632 at depth 13).
Attacks of sliding pieces are looked up with one instruction (`pext`) where the processor has it,
the history tables take half the memory, and scoring plain quiet moves takes a short cut.
Loading remembered evaluations ahead of time made no difference.

**After v23:** 31% faster, again with exactly the same positions searched (12,751,873 at depth 12).
Most of it, 26%, comes from positions in check: v23 played every move there on a copy of the board,
to count the king's ways out and to test whether it is legal. Now only legal moves are generated,
worked out from the pieces that give check, the squares in between and the pinned pieces. Finding
out the type of a piece without a division, not looking up sliders twice in the exchange
evaluation, killer moves kept at hand while scoring, and 16-bit corrections add 4% together.

**Where the time goes now** (callgrind after the first of these steps, 4,619 instructions per position,
5,255 for v20): search and choosing the next move 23%, evaluation 21%, scoring moves 16%,
making moves 9%, move generation 7%, captures in the search 6%, exchanges 5%, testing for check 2%.

**Size of the transposition table:** in slow games 64 MB is enough. To reach the depths v23 had in 18
games against Stockfish (2.7 seconds and 7 million positions per move, the table kept between
moves), it takes 95% of the time with 16 MB, 114% with 256 MB and 109% with 1 GB, each give or take
about 10%.

**Tried on v21, not kept:** scoring quiet moves only when their turn comes. That saves 56% of the
scoring, but no more than 2% of the time, and changes the order of moves. A recorded profile
(Clang) makes v21 about 3% faster with the same positions searched.

**Tried after v20 and slower:** finding the highest move score eight moves at a time (11%
slower) and judging captures that may lose material only once their turn comes (2% slower).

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

- Try the move from the transposition table before generating the others. This changes the
  order of moves a little, so it needs a match

**Compiler:** built with Clang 21 and link-time optimization (`--toolchain clang.toml`), v19
with the changes above is 11% faster than with GCC 15.2, again with the same positions
searched. Clang without link-time optimization gives 5%, a recorded profile on top another 4%
(not used, since it needs a run of the engine for every build).

**What did not help:** link-time optimization (no difference) and profile-guided
optimization (7% slower) with GCC 15.2.
