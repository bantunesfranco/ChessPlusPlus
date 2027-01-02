# Match Results

Every change to playing strength is measured by a match against the version before it.
Newest last. Wins, draws and losses are from the new version's point of view.

**Conditions:** 15 ms per move, 16 MB hash, random 8-ply openings with a depth-4 score
within 80 centipawns, each played once with either colour. The Elo range is the 95%
confidence interval; a range that includes 0 means the change is not proven either way.
Such short games exaggerate differences, so compare rows with each other rather than
with ratings elsewhere.

v9 was measured with a clock of 2 seconds plus 20 ms per move instead, v14 and v15 at 50 ms per
move and 32 MB hash, v16 like v9 with a clock. The match of v15 stopped early, once a gain of 20 Elo was reached, so its
number is probably too high.

**How to run one** (POSIX only):

```sh
forge build -p release && cp build/release/bin/chess-uci /tmp/old   # before the change
forge build -p release                                              # after it
build/release/bin/chess-match build/release/bin/chess-uci /tmp/old 300 15 7
```

The arguments are the number of games, milliseconds per move (or a clock such as
`3000+30`) and games at once. Keep one
processor core free. For a small effect, play 1000 games or more.

## Versions

| Version | Change | Opponent | Games | W | D | L | Score | Elo (95% range) |
|---|---|---|---|---|---|---|---|---|
| v1 | Correct rules, basic alpha-beta, UCI | v1 (check of the setup) | 60 | 26 | 8 | 26 | 50.0% | 0 (-83 to +83) |
| v2 | Null move, late move reductions, check extensions, aspiration windows, cheaper capture search | v1 | 300 | 291 | 4 | 5 | 97.7% | +649 (+556 to +848) |
| v3 | King table was upside down, pawns on the 7th rank were worth less than on the 6th | v2 | 300 | 192 | 25 | 83 | 68.2% | +132 (+94 to +174) |
| v4 | Passed, isolated and doubled pawns, mobility, king safety, bishop pair, rook files | v3 | 300 | 180 | 43 | 77 | 67.2% | +124 (+87 to +164) |
| v5 | Pawn shield removed: no benefit in 1900 games, see below | v4 | | | | | | not worse |
| v6 | Transposition table: buckets, ageing, 16-byte entries, used in capture search, prefetching | v4 (same evaluation) | 1000 | 436 | 223 | 341 | 54.8% | +33 (+14 to +52) |
| v7 | Magic bitboards, pruning, exchange evaluation, better history (parts below) | v6 | 600 | 439 | 95 | 66 | 81.1% | +253 (+224 to +285) |
| v8 | Evaluation weights tuned on 12,000 of v7's own games | v7 | 1000 | 570 | 193 | 237 | 66.6% | +120 (+100 to +141) |
| v9 | Spends its clock where it matters (games with a clock only) | v8 | 600 | 260 | 196 | 144 | 59.7% | +68 (+45 to +91) |
| v10 | Weights tuned again, on 12,000 of v8's games | v9 | 1000 | 447 | 247 | 306 | 57.0% | +49 (+31 to +68) |
| v11 | Remembers between moves which quiet moves worked | v10 | 1000 | 389 | 279 | 332 | 52.8% | +20 (+2 to +38) |
| v12 | New evaluation terms: connected pawns, outposts, kings near passed pawns, threats | v11 | 1000 | 433 | 249 | 318 | 55.8% | +40 (+21 to +59) |
| v13 | King safety: safe checks, weak squares, pawn shelter and storm; weights fitted to v12's games | v12 | 1000 | 434 | 252 | 314 | 56.0% | +42 (+23 to +61) |
| v14 | Singular extensions; prunes late quiet moves harder, guided by whether the position improves and by what worked as a reply (parts below) | v13 | 1000 | 398 | 319 | 283 | 55.8% | +40 (+22 to +58) |
| v15 | 33% faster, see performance_notes.md; recognises drawn endgames, which was not a gain by itself | v14 with drawn endgames | 193 | 76 | 76 | 41 | 59.1% | +64 (+26 to +103) |
| v16 | Spends the clock by how hard the choice is, and more of it (games with a clock only) | v15 | 1000 | 336 | 376 | 288 | 52.4% | +17 (0 to +34) |
| v17 | Weights tuned with Stockfish's scores as the target, instead of the engine's own | v16 | 1000 | 379 | 279 | 342 | 51.8% | +13 (-5 to +31), not proven |
| v18 | Skips captures that lose more than two pawns | v17 | 154 | 73 | 42 | 39 | 61.0% | +78 (+32 to +127), stopped early |
| v19 | Judges captures by the evaluation's own values (a bug since v8); knows that the wrong bishop does not win | v18 | 1000 | 348 | 336 | 316 | 51.6% | +11 (-6 to +29), not proven |
| v20 | Learns during the game how wrong its evaluation is for a pawn structure and which captures work; 5.5% faster | v19 | 1500 | 543 | 488 | 469 | 52.5% | +17 (+3 to +32) |
| v21 | 20% faster; the capture search no longer reads a leftover note about an unrelated move | v20 | 1000 | 403 | 332 | 265 | 56.9% | +48 (+31 to +66) |
| v22 | Uses remembered search scores as estimates, corrects its evaluation by the pieces too, searches less where one reply should refute | v21 | 1000 | 406 | 329 | 265 | 57.0% | +49 (+32 to +67) |
| v23 | Searches less where a refutation is expected, deeper only after checks that matter, and corrects its evaluation by the last two moves | v22 | 1000 at 200 ms | 329 | 405 | 266 | 53.1% | +22 (+5 to +39) |
| v24 | 30% faster; more time for the middlegame; fixes for an unproven move at the end of the time and for scores that skipped moves left too low | v23 | 500 at 10 s + 0.1 s | 146 | 293 | 61 | 58.5% | +60 (+41 to +79) |
| v25 | ProbCut, two plies deeper if one move is by far the only good one, keeps late quiet moves with a good record | v24 | 500 at 10 s + 0.1 s | 119 | 295 | 86 | 53.3% | +23 (+5 to +41) |

## Single features

Each feature is tested by playing the version that has it against a copy without it.

| Version | Feature | Games | W | D | L | Score | Elo (95% range) | Kept |
|---|---|---|---|---|---|---|---|---|
| v2 | Check extensions | 360 | 178 | 59 | 123 | 57.6% | +53 (+21 to +87) | yes |
| v2 | Aspiration windows | 360 | 176 | 64 | 120 | 57.8% | +54 (+22 to +88) | yes |
| v4 | Mobility | 300 | 175 | 51 | 74 | 66.8% | +122 (+85 to +161) | yes |
| v4 | Attack on the enemy king | 300 | 129 | 69 | 102 | 54.5% | +31 (-3 to +66) | yes, probably helps |
| v4 | Bishop pair and rook files | 300 | 129 | 63 | 108 | 53.5% | +24 (-11 to +60) | yes, probably helps |
| v4 | Pawn structure | 300 | 133 | 53 | 114 | 53.2% | +22 (-14 to +58) | see next row |
| v4 | Pawn structure, more games | 1000 | 418 | 204 | 378 | 52.0% | +14 (-5 to +33) | yes, probably helps |
| v4 | Pawn shield | 300 | 121 | 54 | 125 | 49.3% | -5 (-40 to +31) | see next rows |
| v4 | Pawn shield, more games | 1000 | 384 | 201 | 415 | 48.4% | -11 (-30 to +8) | see next row |
| v4 | Pawn shield, 100 ms per move | 600 | 213 | 152 | 235 | 48.2% | -13 (-37 to +11) | no, removed in v5 |

## Transposition table

The parts of v6, all with the evaluation of v4. The 1 MB table fills up quickly, as a
normal one does in long games.

| Change | Against | Hash | Games | W | D | L | Score | Elo (95% range) |
|---|---|---|---|---|---|---|---|---|
| Buckets, ageing, 16-byte entries | v4 | 1 MB | 600 | 241 | 141 | 218 | 51.9% | +13 (-11 to +38) |
| + use in capture search | row above | 1 MB | 600 | 261 | 131 | 208 | 54.4% | +31 (+6 to +56) |
| Both together | v4 | 16 MB | 600 | 212 | 158 | 230 | 48.5% | -10 (-34 to +13) |
| Both together + prefetching | first row | 16 MB | 1000 | 462 | 217 | 321 | 57.0% | +49 (+30 to +69) |

Without prefetching, waiting for memory cost the capture search about 15% of its speed.

## Speed and pruning

The parts of v7, each against the row above it (the first against v6), with 16 MB hash.

| Change | Games | W | D | L | Score | Elo (95% range) | Kept |
|---|---|---|---|---|---|---|---|
| Magic bitboards: 50% more positions per second | 600 | 307 | 109 | 184 | 60.2% | +72 (+47 to +98) | yes |
| Picking moves lazily instead of sorting | 1000 | 371 | 237 | 392 | 48.9% | -7 (-26 to +12) | yes, same strength and same play on every compiler |
| Pruning at low depth when far ahead or behind | 1000 | 412 | 220 | 368 | 52.2% | +15 (-4 to +34) | yes, probably helps |
| Exchange evaluation: losing captures last or skipped | 1000 | 506 | 241 | 253 | 62.6% | +90 (+71 to +109) | yes |
| History also learns from moves that failed | 1000 | 407 | 247 | 346 | 53.0% | +21 (+3 to +40) | yes |

## Tuning

`chess-tune` fitted the weights to 1,056,472 quiet positions from 12,000 games of v7 at
depth 7. Error is on positions that were kept out of the fit; the hand-made weights had
0.03206.

| Weights | Error | Against | Games | W | D | L | Score | Elo (95% range) | Kept |
|---|---|---|---|---|---|---|---|---|---|
| Every square on its own | 0.03035 | v7 | 1000 | 556 | 184 | 260 | 64.8% | +106 (+86 to +127) | no |
| Endgame squares mirrored left to right | 0.03035 | v7 | 1000 | 570 | 193 | 237 | 66.6% | +120 (+100 to +141) | yes, v8 |
| The same | | row 1 | 750 | 283 | 187 | 280 | 50.2% | +1 (-20 to +23) | |

The first set liked a king on a1 in endgames, a fluke of a few games. Mirroring removes
that at no cost.

**Second round (v10):** 952,662 positions from 12,000 games of v8. The error on unseen
positions went from 0.03122 to 0.03075. Positions after 20 plies without a capture or pawn
move are now left out: they were only 12% of the total, but drawn games with aimless
shuffling had made a king on g7 look terrible and queens weak in endgames.

## Time management

Forced moves are played at once, settled ones early, and unclear ones get up to four times
the usual share of the clock. No game was lost on time.

| Clock per side | Against | Games | W | D | L | Score | Elo (95% range) |
|---|---|---|---|---|---|---|---|
| 2 s + 20 ms per move | v8 | 600 | 260 | 196 | 144 | 59.7% | +68 (+45 to +91) |
| 6 s + 60 ms per move | v8 | 200 | 80 | 65 | 55 | 56.2% | +44 (+4 to +84) |

**v16:** if most of the work of a depth goes into the best move, the choice is clear and the
search stops sooner; if it is spread over several moves, it goes on longer. In half of 72
positions from games against Stockfish 75% or more went into the best move, in a quarter less
than half. The engine also plans for 22 more moves instead of 30, because it used only about
three quarters of the time it aimed for. Against v15, with a clock of 2 s + 20 ms and 32 MB
hash, no game lost on time:

| Version | Games | W | D | L | Score | Elo (95% range) | Kept |
|---|---|---|---|---|---|---|---|
| Only the first | 1000 | 323 | 384 | 293 | 51.5% | +10 (-6 to +27) | |
| Both | 1000 | 336 | 376 | 288 | 52.4% | +17 (0 to +34) | yes, v16 |

## Search refinements that were tried for v11

First attempts, each against the row above it (the first against v10):

| Change | Games | W | D | L | Score | Elo (95% range) | Kept |
|---|---|---|---|---|---|---|---|
| Reduce when no move is known to try first | 1000 | 374 | 264 | 362 | 50.6% | +4 (-14 to +23) | no |
| Prune more when the position is getting worse | 1000 | 338 | 250 | 412 | 46.3% | -26 (-45 to -7) | no |
| Continuation history, cleared before every move | 1000 | 344 | 245 | 411 | 46.7% | -23 (-42 to -5) | no |
| Singular extensions | 1000 | 348 | 277 | 375 | 48.6% | -9 (-28 to +9) | no |

Corrected versions, each against v10:

| Change | Games | W | D | L | Score | Elo (95% range) | Kept |
|---|---|---|---|---|---|---|---|
| History survives between moves at half strength | 1000 | 389 | 279 | 332 | 52.8% | +20 (+2 to +38) | yes, v11 |
| Milder pruning by whether the position improves | 1000 | 374 | 270 | 356 | 50.9% | +6 (-12 to +25) | no |
| Continuation history that survives between moves | 1000 | 389 | 250 | 361 | 51.4% | +10 (-9 to +28) | no |
| Singular extensions and reducing without a move | 1000 | 385 | 261 | 354 | 51.5% | +11 (-8 to +29) | no |
| All of them together, against v11 | 2000 | 714 | 533 | 753 | 49.0% | -7 (-20 to +6) | no |

They may be worth another try at longer times per move, where searches are deeper.

**Second try, at 100 ms per move** and 64 MB hash, each against v13:

| Change | Games | W | D | L | Score | Elo (95% range) | Kept |
|---|---|---|---|---|---|---|---|
| Singular extensions and reducing without a move | 600 | 210 | 230 | 160 | 54.2% | +29 (+7 to +51) | yes |
| Continuation history | 600 | 181 | 212 | 207 | 47.8% | -15 (-38 to +7) | no |
| Milder pruning by whether the position improves | 600 | 194 | 224 | 182 | 51.0% | +7 (-15 to +29) | no |

## New evaluation terms (v12)

Fitted together with all other weights to the same 952,662 positions as v10. The error on
unseen positions went from 0.03076 to 0.03006. Played against v10 as well, before v11
existed: 425 wins, 244 draws, 331 losses, +33 Elo (+14 to +52).

## Bratko-Kopec test

Solved of 24 at 10 seconds per position and 64 MB hash, several positions at a time. A
difference of one or two can be luck.

| Version | v1 | v6 | v8 | v11 | v12 | v13 |
|---|---|---|---|---|---|---|
| Solved | 14 | 16 | 18 | 19 | 19 | 19 |

v11 misses 2, 3, 9, 17 and 23; v12 and v13 miss 3, 7, 9, 17 and 23. Counting the share of the
time for which the right move was the first choice, v11 reaches 74% and v13 78%.

This test no longer says much about strength. According to Stockfish 17.1, v13's own move is
better than the expected one in positions 3, 9 and 17, and only 0.1 pawns worse in 23. Keep it
as a check that nothing is broken.

## King safety (v13)

968,077 positions from 12,000 games of v12. To see what the new terms themselves add, all
weights were also fitted to the same positions without them.

| Weights | Error on unseen positions | Against | Games | W | D | L | Score | Elo (95% range) | Kept |
|---|---|---|---|---|---|---|---|---|---|
| v12 | 0.03113 | | | | | | | | |
| Fresh data only | 0.03043 | v12 | 1000 | 406 | 231 | 363 | 52.1% | +15 (-4 to +34) | no |
| With king safety | 0.03012 | v12 | 1000 | 434 | 252 | 314 | 56.0% | +42 (+23 to +61) | yes, v13 |

Here the pawn shelter, removed in v5, comes back: with values from the tuner instead of a
guess, and together with the other king terms.

## Pawn breaks (not kept)

Terms for pawns that attack an enemy pawn or could step up to do so, by whether another pawn
covers the square and whether it is near the enemy king. 966,123 positions from 12,000 games
of v13, each version against v13:

| Weights | Error on unseen positions | Games | W | D | L | Score | Elo (95% range) | Kept |
|---|---|---|---|---|---|---|---|---|
| v13 | 0.03155 | | | | | | | |
| All fitted again, no new terms | 0.03148 | 1000 | 341 | 232 | 427 | 45.7% | -30 (-49 to -11) | no |
| All fitted again, with pawn breaks | 0.03145 | 1000 | 345 | 284 | 371 | 48.7% | -9 (-27 to +9) | no |
| v13's, only the new terms fitted | 0.03153 | 1000 | 354 | 303 | 343 | 50.5% | +4 (-14 to +22) | no |

A better prediction made the engine weaker here. The new weights are 5 to 10% larger
overall, while the margins for pruning stayed the same; that may be the reason. When tuning
again, test the refitted weights on their own, and keep their scale.

**For later:** the code is on the branch `pawn-breaks`. Try it again once the search is deeper,
at 50 ms per move or more, first as it is and then in a smarter version. Whether a break is
good depends on what follows, so that version should also know:

- whether a rook or queen of ours is ready on the file that would open
- whether the centre is closed, which is when breaks matter most
- whose pieces are better placed for an open position
- whether the push leaves a weak pawn or square behind

Start with the open file and the closed centre. Before that, check in lost games against
Stockfish whether missed or badly timed breaks cost points at all, and which kind.

## Harder pruning (v14)

Each change alone on top of v13 with singular extensions, at 50 ms per move and 32 MB hash.
The matches stopped once a gain of 30 Elo was out of reach, which makes the numbers look
worse than the changes are: read them as "no clear gain". Positions are those searched to
depth 13 (depth 12 where marked *), compared with the version without the change.

| Change | Positions | Games | W | D | L | Score | Elo (95% range) |
|---|---|---|---|---|---|---|---|
| Losing captures: skip in the last 6 plies if they lose over 0.8 pawns per ply, else reduce | 70% | 295 | 95 | 101 | 99 | 49.3% | -5 (-37 to +27) |
| Losing captures: skip in the last 3 plies if they lose over 2 pawns per ply, else reduce | 86%* | 135 | 36 | 51 | 48 | 45.6% | -31 (-78 to +15) |
| Late quiet moves: reduce more, and skip after half as many | 78% | 108 | 29 | 39 | 40 | 44.9% | -36 (-89 to +17) |
| Late quiet moves: only reduce more | 86%* | 326 | 104 | 105 | 117 | 48.0% | -14 (-45 to +17) |
| Reduce late moves at the root as well | 92% | 255 | 74 | 95 | 86 | 47.6% | -16 (-50 to +17) |
| Null move: reduce more, above all when far ahead | 119% | 236 | 72 | 81 | 83 | 47.7% | -16 (-52 to +20) |

Together, some of them work. The second row is v14: it reduces late quiet moves more and
skips them after half as many, but only while the position is not improving, and sorts them
with continuation history. None of these parts was a clear gain by itself.

| Combination | Positions* | Games | W | D | L | Score | Elo (95% range) | Kept |
|---|---|---|---|---|---|---|---|---|
| Losing captures, late quiet moves, root and null move | 42% | 488 | 155 | 181 | 152 | 50.3% | +2 (-22 to +27) | no |
| Late quiet moves, improving and continuation history | 84% | 366 | 141 | 118 | 107 | 54.6% | +32 (+3 to +62) | yes, v14 |

As a control, the version they were tested against played its own copy to exactly 50% in
500 games.

Move ordering is not the problem: in 91% of cutoffs the first move was enough.

More cuts on top of v14, each only while the position is not improving, against v14:

| Change | Positions* | Games | W | D | L | Score | Elo (95% range) |
|---|---|---|---|---|---|---|---|
| Losing captures, first version | 75% | 179 | 51 | 61 | 67 | 45.5% | -31 (-73 to +10) |
| Skip quiet moves with a bad record in the last 4 plies | 87% | 134 | 37 | 43 | 54 | 43.7% | -44 (-94 to +4) |
| Both | 65% | 182 | 56 | 53 | 73 | 45.3% | -33 (-76 to +10) |

**Worth another try: losing captures.** The first version came closest to even while searching
30% fewer positions. Ideas: the first version again at more time per move, only reducing
without ever skipping (96%* of the positions, not played yet). Check first whether the captures it skips are ever good sacrifices.

## v14 against Stockfish 17.1

At 2 minutes plus 1 second per side, 64 MB hash, Stockfish limited with UCI_Elo:

| Stockfish at | Games | W | D | L | Score |
|---|---|---|---|---|---|
| 2850 | 20 | 15 | 3 | 2 | 82.5% |
| 3000 | 20 | 5 | 4 | 11 | 35.0% |
| 3150 | 20 | 2 | 4 | 14 | 20.0% |

Together that is about 2970 on Stockfish's scale (2890 to 3040). Other scales differ.

**Where v14 loses ground.** Stockfish at full strength scored its own choice and v14's move
for 2661 moves, those made before a game was decided. 49% were its choice, and the average
move cost 0.10 pawns. 38 cost a pawn or more, 30 of them in the middlegame. With 20 seconds
to think, v14 corrected 15 of the 38; the other 23 look like errors of judgement.

- **Drawn endgames:** in 7 games v14 saw itself 1.7 to 4.3 pawns ahead on average over the
  whole endgame, while Stockfish saw 0.0 to 0.3. All were drawn. Typical: it has no pawns
  left, or the bishops are on opposite colors.
- **Middlegames with queens:** v14 is about 1 pawn more optimistic than Stockfish, against
  0.5 without queens. In many of the misjudged positions its own king is exposed.

The two scales differ, and the move an engine picks always looks a little too good to it, so
only the differences between kinds of positions mean much.

## Drawn endgames (kept, same strength as v14)

An advantage counts less where it is hard to win with: without pawns and at most a bishop
ahead, with bishops on opposite colors, and the fewer pawns the stronger side has left.
Against v14 at 50 ms per move, stopped once a gain of 20 Elo was out of reach:

| Rules | Games | W | D | L | Score | Elo (95% range) | Kept |
|---|---|---|---|---|---|---|---|
| No pawns, opposite bishops | 669 | 207 | 239 | 223 | 48.8% | -8 (-29 to +13) | |
| Few pawns as well | 1291 | 421 | 455 | 415 | 50.2% | +2 (-14 to +17) | yes |

Not a gain in strength, but the scores are more honest: rook against bishop is now worth 0.15
pawns instead of 2.65. `chess-tune` knows these rules since v17.

## Combined king danger (not kept)

In middlegames with queens, v14 is more optimistic than Stockfish when either king lacks
pawns in front of it: by 1.35 pawns without any at its own king (0.6 with all three), by 1.5
without any at the other (0.3 with all three). So one number was tried that takes everything
together: attackers, weak squares, safe checks, open files, defenders and whether there is a
queen. In the 966,123 positions from v13's games it goes well with the results: the attacker
scores 47% at 0, 64% at 10, 73% at 20 and 82% at 31.

Only its own values were fitted; the error on unseen positions went from 0.03155 to 0.03147.
At 50 ms per move, against the version with the drawn endgame rules, stopped once 20 Elo was
out of reach:

| Games | W | D | L | Score | Elo (95% range) |
|---|---|---|---|---|---|
| 596 | 186 | 209 | 201 | 48.7% | -9 (-31 to +14) |

It may count twice what the older king terms count already. If it is tried again, it should
replace them instead of adding to them.

**With pawn breaks and the pawn shield:** missing or far advanced shield pawns and pawn breaks
near the king also raise the danger, and the older king terms were fitted again together with
the new ones, so that nothing counts twice. Error on unseen positions 0.03147. It did not help
either:

| Games | W | D | L | Score | Elo (95% range) |
|---|---|---|---|---|---|
| 500 | 168 | 151 | 181 | 48.7% | -9 (-35 to +16) |

The code is on the branch `tuning-scripts`, in `tuning/combo/combo.patch` with the weights in
`w.txt`.

## Learning from Stockfish (v17)

All attempts to tune on v13's own scores had failed: they predicted better without playing
better. So Stockfish 17.1 scored 370,373 positions from the same games, searching 2000
positions for each. Its scores agree with a longer look to 98%, the engine's own to 90%. The
rules stay the same; only their weights change.

- **Mix:** 200,000 endgames, all 50,000 middlegames with queens and a king without pawns in
  front, 80,000 other middlegames and 40,000 openings.
- **Target:** 80% score, 20% result of the game.
- **Fit:** the error on unseen positions went from 0.01577 to 0.01369, or 13%. Fits to the
  engine's own scores gained 1% or less.
- **Size:** the fit alone made everything smaller, a knight in the middlegame 295 instead of
  408. `chess-tune` now keeps the average size of the scores, because the search has margins
  that depend on it. Whether that matters was not tested.

At 50 ms per move and 32 MB hash against v16: 379 wins, 279 draws, 342 losses, +13 Elo (-5 to
+31). Kept although it is not proven. More positions are unlikely to help, since the error on
unseen positions is hardly larger than on those used for the fit.

## Losing captures, second try (v18)

Before choosing a rule, all captures that lose material were counted in searches to depth 12
of 40 positions from games against Stockfish, where the window is closed and they do not give
check. They take 16% of all positions. How many turned out good, by what they lose:

| Loses | Good |
|---|---|
| up to 1 pawn | 3% |
| 1 to 2 pawns | 1% |
| more than 2 pawns | 0.2% |

How many plies are left hardly matters. The first try let a capture lose 0.8 pawns per ply, so
near the end of a line it skipped the few good ones, and further away it kept the hopeless
ones. Now every capture that loses more than 2 pawns is skipped, up to 8 plies from the end,
and the others are searched as before. That saves 15% of the positions to depth 13.

Against v17 at 50 ms per move and 32 MB hash: 73 wins, 42 draws, 39 losses, stopped early once
a gain of 20 Elo was reached. Something else was using part of the computer at the time, which
slowed down both sides alike. The gain is likely much smaller than 78 Elo.

The rule judges exchanges by textbook values, not by those of the evaluation. Counted on v19,
that does no harm: every capture it skips loses more than two pawns by the real values as well,
and they are good in only 0.2% of the cases. With the real values it would skip 3% more, mostly
a rook for a minor piece in the endgame, but 0.5 to 1.2% of those are good. So it stays.

## Counted rules for quiet moves and passing (not kept)

Counted like the losing captures, on top of v18: from 2.5 pawns behind, fewer than one in 400
quiet moves is good at any depth; 1 to 3% of the late moves that are skipped despite a good
record are; and searching less deeply after a null move gives the same answer when at least
2.5 pawns ahead, but cuts wrongly in 8 to 15% of the cases when it is close. The rules made
from that: skip quiet moves from 1.2 pawns plus 0.3 per ply behind, up to 8 plies from the
end; do not skip late ones with a good record; reduce the null move by one or two plies more
from 2 and 4 pawns ahead. All together they save 7% of the positions in a typical search.

Against v18 at 50 ms per move and 32 MB hash: 124 wins, 157 draws, 146 losses, -18 Elo (-44 to
+8), stopped once a gain of 20 Elo was out of reach.

## Pawn breaks and king danger with Stockfish as the teacher (not played)

Fitted to Stockfish's scores like v17, they explain almost nothing new: the error on unseen
positions goes from 0.01378 to 0.01377 with pawn breaks and to 0.01375 with breaks, shield and
king danger together. Such a fit takes seconds and is a quick way to test new terms.

## A bonus for the side to move (not kept)

Of 25 features that could explain what the evaluation misses against Stockfish's scores on
61,729 positions, one stands out: whose turn it is. It is worth 0.37 pawns and explains 10.5%
of the squared error, all others less than 0.4% each. Fitted, the bonus is 0.38 pawns in the
middlegame and 0.24 in the endgame.

Against v18 at 50 ms per move and 32 MB hash: 139 wins, 174 draws, 156 losses, -13 Elo (-38 to
+12), stopped once a gain of 20 Elo was out of reach. The search looks at the next moves
anyway, so it may know already what the turn is worth. A smaller bonus was not tried.

## v18 against Stockfish 17.1 and v14

At 2 minutes plus 1 second per side, 64 MB hash, Stockfish limited with UCI_Elo. The openings
at 2850 are those v14 had.

| Stockfish at | Games | W | D | L | Score | v14's score |
|---|---|---|---|---|---|---|
| 2850 | 20 | 17 | 1 | 2 | 87.5% | 82.5% |
| 3000 | 50 | 16 | 15 | 19 | 47.0% | 35.0% |
| 3190 | 50 | 3 | 18 | 29 | 24.0% | not played |

Together that is about 3009 on Stockfish's scale (2957 to 3061), against 2970 (2890 to 3040) for
v14. Both do better against 2850 than their results at the other levels suggest, so the scale
is not even, and versions should be compared at the same levels.

**Directly against v14,** with a clock of 2 s + 20 ms and 32 MB hash, a fixed 500 games: 232
wins, 123 draws, 145 losses, 58.7%, +61 Elo (+35 to +88). The steps from v14 to v18 add up to
+170, which shows how much matches that stop early exaggerate.

**Where v18 loses ground,** analysed like v14, over 6695 moves:

| | v14, 60 games | v18, 120 games |
|---|---|---|
| Stockfish's choice | 49% | 49% |
| Average cost of a move | 0.10 pawns | 0.08 pawns |
| Mistakes of a pawn or more, per 60 games | 38 | 29 |
| of these in the middlegame | 30 | 20 |
| corrected with 20 seconds to think | 39% | 36% |
| Too optimistic in endgames without pawns of its own | 2.2 pawns | 0.1 pawns |
| Too optimistic in endgames, on average | 1.7 pawns | 1.1 pawns |

The opponents differ a little (v14 had 2850, 3000 and 3150 in equal parts), so small
differences mean nothing. The drawn endgame rules did what they should. Two kinds of endgames
are still misjudged: a bishop with a rook pawn whose last square it cannot cover (v18 sees 5.7
pawns, Stockfish 0.4 to 0.6, in 2 games of over 80 moves each), and a few pawns more in
positions where nothing can break through. Most of the cost, 55%, is in the middlegame.

**Since then:** a rook pawn with bishops that do not cover its corner now counts as a draw if
the other king is next to the corner. That can be proven, see `has_dead_rook_pawns()`, so no match
was played. Stockfish does not see it either: in 201 of 600 random positions of this kind it
gives the stronger side more than 0.6 pawns after 400,000 positions.

**A bug that this brought to light:** the capture search skips captures that cannot make up for
being far behind, but judged them by the textbook values (rook 5, queen 9 pawns) instead of
those of the evaluation, which has had a rook at up to 7.4 and a queen at up to 14 pawns since
it was tuned (v8). So it could overlook that taking a rook or queen saves the game. In one of
the endgames above it believed that promoting to a rook next to the king wins.

The fixed version against v18 at 50 ms per move and 32 MB hash, a fixed 1000 games: 348 wins,
336 draws, 316 losses, +11 Elo (-6 to +29). Kept as v19, since it corrects an error.

## Learning during the game (v20)

**Correction history:** when the search finds that a position is worth more or less than its
evaluation, it remembers the difference for the pawn structure, by at most 0.8 pawns, and
corrects other positions with the same pawns. **Capture history:** like the history of quiet
moves, by piece, target square and what is taken. Both start empty in every game. At 50 ms per
move and 32 MB hash, a fixed number of games each:

| Change | Against | Games | W | D | L | Score | Elo (95% range) | Kept |
|---|---|---|---|---|---|---|---|---|
| Correction by pawns | v19 | 500 | 172 | 173 | 155 | 51.7% | +12 (-13 to +37) | yes |
| + correction by the pieces left | row above | 500 | 154 | 152 | 194 | 46.0% | -28 (-54 to -3) | no |
| + capture history | first row | 500 | 174 | 179 | 147 | 52.7% | +19 (-6 to +43) | yes |
| Both kept ones, 5.5% faster | v19 | 1500 | 543 | 488 | 469 | 52.5% | +17 (+3 to +32) | yes, v20 |

The second correction shows once more that better scores need not mean better play: judged by
Stockfish's scores in 2524 positions from real games, the evaluation is 1.76 pawns off without
correction, 1.48 with the pawns and 1.26 with pawns and pieces.

## Candidates for v21

Each against v20 at 50 ms per move and 32 MB hash, a fixed 500 games, both built with Clang.
That is only enough to throw out what is clearly bad. The limits come from counting, in
searches of 40 positions from games against Stockfish, how often a decision was right.

| Change | W | D | L | Score | Elo (95% range) | |
|---|---|---|---|---|---|---|
| Stop looking when 0.6 pawns plus 0.2 per ply ahead, if the position improves | 173 | 175 | 152 | 52.1% | +15 (-10 to +39) | candidate |
| Do not skip late quiet moves with a good record | 168 | 175 | 157 | 51.1% | +8 (-17 to +32) | candidate |
| Bonus for the side to move, 0.12 pawns, 0.08 in the endgame | 164 | 177 | 159 | 50.5% | +3 (-21 to +28) | no |
| Null move one or two plies less deep from 2 and 4 pawns ahead | 158 | 185 | 157 | 50.1% | +1 (-24 to +25) | no |
| Skip quiet moves from 0.8 pawns plus 0.4 per ply behind | 157 | 169 | 174 | 48.3% | -12 (-37 to +13) | no |
| Remember quiet moves as follow-ups to the own move two turns ago as well | 154 | 162 | 184 | 47.0% | -21 (-46 to +4) | no |

**Stopping when far ahead:** v20 asks for 0.8 pawns per ply left, and one ply less if the
position improves. The count shows that the number of plies hardly matters, but improving does.
From about a pawn ahead, stopping is wrong in 1 to 2% of the cases if the position improves and
in 5 to 9% if it does not.

Skipping quiet moves earlier has now failed twice. The two candidates are on the branch
`v21-candidates`.

**Together they lost the long match** against v20, a fixed 1500 games: 461 wins, 526 draws, 513
losses, 48.3%, -12 Elo (-26 to +2). So they stay out. The best two of six changes in 500 games
each look better than they are, because picking the best also picks the luckiest.

## Trying the hash move before generating the others (not kept)

In 56 positions from real games it searches 2.7% more positions per second and reaches depth 11
in 10% less time in all, because the other moves are sorted later, with fresher history. Against
v20 at 50 ms per move and 32 MB hash, a fixed 1500 games: 489 wins, 523 draws, 488 losses,
50.0%, +0 Elo (-14 to +14). No gain, for a more complicated way to pick moves, so it stays out.

## v20 against Stockfish 17.1

At 2 minutes plus 1 second per side, 64 MB hash, Stockfish limited with UCI_Elo, with the same
openings as v18. v20 is built with Clang, v18 was with GCC, which is about 10% of speed.

| Stockfish at | Games | W | D | L | Score | v18's score |
|---|---|---|---|---|---|---|
| 3000 | 50 | 25 | 8 | 17 | 58.0% | 47.0% |
| 3190 | 50 | 4 | 23 | 23 | 31.0% | 24.0% |

Together that is about 3054 on Stockfish's scale (2996 to 3111), against 2984 (2926 to 3042) for v18 at
the same two levels.

**Where v20 loses ground,** analysed like v14 and v18, over 5622 moves:

| Same 100 openings and opponents | v18 | v20 |
|---|---|---|
| Mistakes of a pawn or more | 50 | 45 |
| Mistakes of two pawns or more | 7 | 2 |
| Games with at least one | 39 | 31 |
| Not corrected with 20 seconds to think | 29 | 30 |

v20 plays Stockfish's choice in 52% of its moves and loses 0.08 pawns per move on average; 52% of
that is in the middlegame. Of its 28 big middlegame mistakes, 16 lose material within seven
moves, and 13 of those stay wrong with 20 seconds. So what is left in the middlegame is mostly
short-range tactics that more time does not bring to light.

**Quiet checks in the capture search (not played):** tried on those 16 positions, with checks
that do not lose the piece in the first ply of the capture search. With 3.5 seconds each, v20
makes a big mistake again in 10 and the new version in 11; with 12 seconds both in 9. It takes 7%
longer to the same depth. So the missed tactics do not hinge on such checks.

**With a full minute** v20 repeats only 5 of the 16 mistakes, against 10 with 3.5 seconds, so it is
depth that is missing after all. In four of six lines where it notices the danger only once the
reply is played, that reply is a quiet move with a threat.

**Taking threats seriously (not kept):** quiet moves that attack something worth more than the
piece itself are tried early, never skipped and never reduced. On 34 positions with missed
tactics, 13 big mistakes instead of 18 at 3.5 seconds each, for 16% more time to the same depth.
Against v20 at 50 ms per move and 32 MB hash, a fixed 1500 games: 464 wins, 509 draws, 527 losses,
47.9%, -15 Elo (-29 to -0). Finding more of the hard tactics does not make up for the lost depth.

**v21, faster and with a small fix:** the changes in `performance_notes.md` after v20, together
20% faster, against v20 at 50 ms per move and 32 MB hash, a fixed 1000 games: 403 wins, 332
draws, 265 losses, 56.9%, +48 Elo (+31 to +66). That is more than the 10 to 15 Elo expected from
the speed. Checked afterwards: v20 was the right one, and both used the same time per move. How much
comes from the speed and how much from the fix was not measured, and with more time per move the
gain is probably smaller.

**v21 against Stockfish 17.1**, with the same openings, time (2 minutes + 1 second) and hash (64 MB)
as v20, 50 games per level:

| Stockfish level | v20 | v21 |
|---|---|---|
| 3000 | 25 wins, 8 draws, 17 losses, 58% | 24 wins, 9 draws, 17 losses, 57% |
| 3190 | 4 wins, 23 draws, 23 losses, 31% | 5 wins, 18 draws, 27 losses, 28% |
| Together | about 3054 (2996 to 3111) | about 3039 (2979 to 3098) |

So the gain of the fast games does not show here. 100 games are too few to rule out one of 20 or 30
Elo, but more speed helps less in slow games.

## Three search ideas from Stockfish (v22)

- **Remembered scores:** if an earlier search of the position says that the evaluation is too high
  or too low, its score is the estimate for passing, for stopping when far ahead, and for the
  capture search.
- **Correction by pieces:** the evaluation is corrected by what was learned about the pieces of
  either side, not only about the pawn structure. The three share the error, so that together
  they do not correct too much.
- **Expected refutation:** where one good reply is expected to refute a position, late quiet moves
  are searched one ply less deeply.

All against v21 with 32 MB hash and a fixed number of games:

| Version | Time per move | Games | Wins | Draws | Losses | Score | Elo |
|---|---|---|---|---|---|---|---|
| Remembered scores | 50 ms | 1000 | 366 | 341 | 293 | 53.6% | +25 (+8 to +43) |
| Correction by pieces | 50 ms | 1000 | 343 | 359 | 298 | 52.2% | +16 (-2 to +33) |
| Expected refutation | 50 ms | 1000 | 348 | 354 | 298 | 52.5% | +17 (+0 to +35) |
| All three | 50 ms | 1000 | 406 | 329 | 265 | 57.0% | +49 (+32 to +67) |
| All three, other openings | 200 ms | 500 | 178 | 213 | 109 | 56.9% | +48 (+25 to +72) |

So the gain is the same with four times as much time per move.

## Reducing late captures and ProbCut (not kept)

- **Late captures:** from the fourth move on, captures were searched less deeply as well, by one ply
  less than quiet moves and depending on how they had done before. 13% less time to the same depth.
- **ProbCut:** from depth 5 on, if a capture that wins enough comes out 1.8 pawns better than needed
  in a search three plies less deep, stop there. 9% less time to the same depth.

Against v22 with 32 MB hash and a fixed number of games:

| Version | Time per move | Games | Wins | Draws | Losses | Score | Elo |
|---|---|---|---|---|---|---|---|
| Late captures | 50 ms | 1000 | 333 | 320 | 347 | 49.3% | -5 (-23 to +13) |
| ProbCut | 50 ms | 1000 | 320 | 359 | 321 | 50.0% | 0 (-18 to +17) |
| ProbCut, other openings | 200 ms | 500 | 150 | 205 | 145 | 50.5% | +3 (-20 to +27) |

Reaching a depth sooner did not make either of them play better.

## Finer extensions and stronger reductions (partly kept, not proven)

- **Deeper:** two plies more instead of one if all other moves are at least 20 points worse than
  what already counts as clearly worse. 26% more time to the same depth.
- **Shallower:** one ply less for the best known move if others are about as good, and either its
  known score is already good enough or a refutation is expected. 20% less time.
- **Stronger refutation:** late quiet moves are searched two plies less deeply instead of one where
  a refutation is expected. 9% less time.

Against v22 at 50 ms per move with 32 MB hash, a fixed 1000 games each, all with the same openings:

| Version | Wins | Draws | Losses | Score | Elo |
|---|---|---|---|---|---|
| Deeper | 324 | 357 | 319 | 50.2% | +2 (-16 to +19) |
| Shallower | 326 | 370 | 304 | 51.1% | +8 (-9 to +25) |
| Stronger refutation | 344 | 340 | 316 | 51.4% | +10 (-8 to +27) |
| Deeper and shallower | 317 | 375 | 308 | 50.4% | +3 (-14 to +20) |

Then in combination, again 1000 games each, with other openings:

| Version | Wins | Draws | Losses | Score | Elo |
|---|---|---|---|---|---|
| Shallower and stronger refutation | 326 | 367 | 307 | 50.9% | +7 (-11 to +24) |
| All three | 317 | 360 | 323 | 49.7% | -2 (-19 to +15) |

Shallower and stronger refutation are in the main version: ahead in all three matches, though none
of them proves it. Deeper is left out.

On the 34 positions with missed tactics, v22 makes 16 big mistakes at 3.5 seconds each, these make
15, 16 and 17.

## Move ordering, checks and a rule for endgames (only the mix kept, for v23)

**Move ordering is good:** in positions that are refuted, the first move searched is the refutation
in 91.7% of cases at depth 11 and 92.5% at depth 14; without a move from an earlier search 81 to 87%
at depths 3 to 6.

**Checks:** a position in check is searched one ply deeper. Without that, the same depth takes only
41% of the time (depth 12). Two versions in between, against the main version (v22 with shallower
and stronger refutation) at 50 ms per move, 1000 games:

- **Mix:** the extra ply only with a single way out of check, or two or three if the check does not
  lose material. 58% of the time.
- **Mix and deeper:** also two plies more if one move is by far the only good one.

**One pawn more in endgames:** judged by Stockfish in 2110 endgames of games against it, won ones
included, a lead is real except with the same pieces on both sides and one pawn more: 16% of it with
one minor piece each, 47% with more pieces. Halving it there (a quarter left with one minor piece and
up to two pawns) brought the scores closer to Stockfish's, 10.3% instead of 12.0% typical error in
winning chances, and lost clearly. Such endgames are drawn with perfect play, but not in practice,
and the engine fought less for a pawn.

| Version | Games | Wins | Draws | Losses | Score | Elo |
|---|---|---|---|---|---|---|
| Mix | 1000 | 324 | 366 | 310 | 50.7% | +5 (-12 to +22) |
| Mix and deeper | 1000 | 319 | 362 | 319 | 50.0% | 0 (-17 to +17) |
| One pawn more counts less | 502, stopped | 125 | 176 | 201 | 42.4% | -53 (-78 to -29) |

**Where v21 loses ground,** analysed like v20: 43 mistakes of a pawn or more in 100 games (v20 45), 28
of them not corrected with 20 seconds to think (30), 57% of the cost in the middlegame (52%).

**Correction by the last two moves:** what was learned about the evaluation after the
same two moves counts as well, next to pawns and pieces. 2% slower. Against the main version at 50 ms
per move, 1000 games: 340 wins, 337 draws, 323 losses, 50.8%, +6 Elo (-12 to +23). Kept as part of v23.

## Three small gains together (v23)

Shallower and stronger refutation, the mix for checks, and the correction by the last two moves were
each ahead at 50 ms per move, but none of them was proven: +7, +5 and +6 Elo. Together against v22
at 200 ms per move with 32 MB hash, a fixed 1000 games with new openings: 329 wins, 405 draws, 266
losses, 53.1%, +22 Elo (+5 to +39). The same depth takes about 65% of the time v22 needs.

So small gains that cannot be told from zero one by one are worth testing together.

**v23 against Stockfish 17.1**, with the same openings, time (2 minutes + 1 second) and hash (64 MB)
as v20 and v21, 50 games per level:

| Stockfish level | v21 | v23 |
|---|---|---|
| 3000 | 24 wins, 9 draws, 17 losses, 57% | 22 wins, 14 draws, 14 losses, 58% |
| 3190 | 5 wins, 18 draws, 27 losses, 28% | 6 wins, 19 draws, 25 losses, 31% |
| Together | about 3039 (2979 to 3098) | about 3054 (2997 to 3110) |

## Use of the clock

v23 spent only 60 to 65% of the time it planned per move and had half of its clock left at move 30.
Two changes, 1000 games each with the old random openings, no game lost on time:

- **Bolder:** plan for 16 more moves instead of 22.
- **Split:** on top of it, 0.6 times the time up to move 12 and 1.2 times in the middlegame, which
  makes about 15, 55 and 30% of the clock for opening, middlegame and endgame.

| Version | Against | Clock | Wins | Draws | Losses | Score | Elo |
|---|---|---|---|---|---|---|---|
| Bolder | v23 | 5 s + 0.05 s | 289 | 440 | 271 | 50.9% | +6 (-8 to +21) |
| Split | bolder | 5 s + 0.05 s | 294 | 438 | 268 | 51.3% | +9 (-5 to +23) |
| Split | v23 | 10 s + 0.1 s | 269 | 484 | 247 | 51.1% | +8 (-7 to +22) |

The bolder clock searched half a ply deeper in the opening, where there is hardly anything to gain,
and no deeper in the middlegame. The split turned that around: its own score dropped by a pawn or
more from one move to the next 142 times in the middlegame instead of 180. After move 50 it has 20%
of the clock left, so there is no reserve for more.

## Lost games, openings and error ranges

Stockfish went through 60 of 250 lost games without one clear mistake. In 28 the loser was a pawn
down for good before move 13, and in 21 of those it had started at least half a pawn down: of the
openings of four random moves per side, 17% gave one side a pawn or more. `chess-match` now picks
every opening move among those almost as good as the best one, which leaves 4%.

Every opening is played with both colours, so the results so far are fair. But the error ranges
took every game as independent. Worked out from pairs of games they are about 7% narrower; the
ranges from here on, and in the table above, are of that kind.

In 13,500 positions of 3000 games that both engines called about even, none of 30 features and no
kind of pawn break went with winning or losing beyond chance.

## v24

A code review brought most of it:

- **Speed:** 30% more positions per second with the same search, see `performance_notes.md`.
- **Unproven moves:** if every move failed to reach the expected score, the one with the highest
  bound went to the front, and was played if the time ran out during the next try. Now the old
  best move stays in front.
- **Skipped moves:** moves that could not reach alpha were skipped without leaving a trace, so the
  score that was stored, and that the evaluation learned from, was too low.
- **Checks at the root** did not count as sound, so they missed their extra ply.
- The split of the clock from above.

Against v23 at 10 s + 0.1 s with 32 MB hash and the new openings: 146 wins, 293 draws, 61 losses,
58.5%, +60 Elo (+41 to +79) after 500 games. 1000 were planned; the match was ended at 500 because
the result was clear. How much each part contributes was not measured.

## Old ideas tried again (v25)

Five ideas that had brought nothing provable were tried again on v24, in two bundles, with the bugs
fixed and with sensible openings:

- **Search:** late quiet moves with a good record are not skipped (+8 on v20), two plies deeper if
  one move is by far the only good one (+2 on v22), ProbCut (0 on v22).
- **Judgement:** pawn breaks (+4 on v13), with their 8 weights fitted again to Stockfish's scores,
  which did not change the error, and a bonus for the side to move (+3 on v20).

Against v24 with 32 MB hash:

| Bundle | Time | Games | Wins | Draws | Losses | Score | Elo | Kept |
|---|---|---|---|---|---|---|---|---|
| Search | 50 ms per move | 1000 | 292 | 468 | 240 | 52.6% | +18 (+2 to +34) | |
| Search, other openings | 10 s + 0.1 s | 500 | 119 | 295 | 86 | 53.3% | +23 (+5 to +41) | yes, v25 |
| Judgement | 50 ms per move | 1000 | 250 | 502 | 248 | 50.1% | +1 (-15 to +16) | no |

How much each of the three search ideas contributes was not measured. Pawn breaks have now
brought nothing on v13 and v24, nor in any of the checks in between.
