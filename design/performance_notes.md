# Performance Notes

Measured on v13, one thread, Ryzen 7 9800X3D. Put off for now: the engine already searches
three times as many positions per second as Stockfish 17.1 (1.67 against 0.56 million),
but needs 17 to 29 times as many for the same depth. Pruning matters more than speed.

**Where the time goes** (callgrind, about 5,800 instructions per position):

| Part | Share |
|---|---|
| Evaluation | 34% |
| Search and choosing the next move | 25% |
| Making moves, hash included | 13% |
| Testing for check | 7% |
| Move generation | 7% |
| Exchange evaluation | 5% |

**Ideas for later.** None of them may change the number of positions searched to a fixed
depth, which makes them easy to check:

- Tell the child search whether it is in check instead of testing again
- Only test for check after moves of the king, of pinned pieces, or out of check
- Remember evaluations, in the transposition table or a small table of their own, and those
  of pawn structures
- Keep an array of the piece on every square, instead of searching the bitboards
- Update the hash of castling rights and en passant only where they change

**What did not help:** link-time optimization (no difference) and profile-guided
optimization (7% slower) with GCC 15.2.
