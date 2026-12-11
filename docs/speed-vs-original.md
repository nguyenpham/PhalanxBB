# Speed: Phalanx BB against the original Phalanx XXV

Measured on 2026-12-11 (Phalanx BB with the evaluation patterns of [versions.md](versions.md) §3, source of
2026-12-11 23:15) on one Apple M1 Pro computer: **1 thread and 64 MB hash for each engine**, no opening book,
no learning. Phalanx XXV is the original program (built from its 2016 source with `-O3`, run as
`phalanx-xxv -b- -l- -t 65536`, driven in xboard "analyze" mode). Phalanx BB 1.0 is driven by UCI. Both engines took
turns on every position, and which one went first alternated, so whatever the computer did meanwhile hit both alike.
Compare the two columns with each other, not with numbers from other computers.

Short version:

| | Phalanx XXV | Phalanx BB | |
|---|---|---|---|
| One evaluation (the same value) | 1.16 µs | **0.72 µs** | **1.6 times faster** |
| Nodes per second | 1.74–1.79 M | **1.95–2.29 M** | **+12 to +28 %** |
| Time to reach depth 12 / 14 / 16 (Stockfish benchmark positions) | 450 / 1,040 / 2,750 ms | 14 / 43 / 93 ms | **24–32 times sooner** |
| Depth reached in 10 s | 20.7 | 36.5 | |
| Strength, 200 games head to head, 10 s + 0.1 s | | 192.5 / 200 (185 wins, 15 draws, 0 losses) | **+880 Elo** in the round robin ([strength.md](strength.md) §4; the slower build of §3: +940) |
| Win at Chess, solved in 5 s | **296 / 300** | 286 / 300 | the original is better |

Phalanx's evaluation is the same in both, value for value. In the original it is a lean C program working on its own
incrementally updated board; in Phalanx BB it is computed from Stockfish's bitboards with precomputed patterns (king
lines, knight squares, pawn neighbours) and bit-parallel attacker counts, and is now 1.6 times faster per call. But
most of the gain is the search: Stockfish's needs far fewer nodes to see as far. (A first, plain bitboard version was
only as fast per call as the original; the pattern rewrite of the king safety and the attack-table reads made the
difference: [versions.md](versions.md) §3.)

## 1. The evaluation alone

Both evaluations timed on the same 20,145 positions from engine games (none with the side to move in check), the
result of every call summed into a checksum: **both checksums are equal** (593,805 and 118,761 below), as they must
be, since the two evaluations return the same value on every position
([how-the-evaluation-is-kept.md](how-the-evaluation-is-kept.md)).

| Way of timing | Phalanx XXV `static_eval()` | Phalanx BB `Phalanx::evaluate()` |
|---|---|---|
| Each position once, positions shuffled, the list five times (100,725 calls, three runs) | 1,151 / 1,206 / 1,162 ns | **712 / 728 / 718 ns** |
| Each position 200 times in a row (4,029,000 calls, three runs) | 279 / 282 / 278 ns | **204 / 205 / 205 ns** |

The first row is closer to a real search, where every call sees a new position (and part of the time is the cache
misses of a new position); in the second everything stays in the CPU's caches and its branch predictor learns each
position, which favours the original's branchy code on a small board. Phalanx BB is faster in both (1.6× and 1.4×).
Before the pattern rewrite the same tools gave Phalanx BB 1,065–1,128 ns and 391–405 ns: about equal to the original
in the first row, slower in the second.

Commands (tools in this repository):

```
cc -std=gnu89 -D_GNU_SOURCE -DGNUFUN -O3 -w -DREP=1 -I<Phalanx-XXV source> tools/phalanx_evalfen.c -o phalanx_evaltime
cd src && make -j build && clang++ -std=c++17 -O3 -DNDEBUG -fno-exceptions -funroll-loops -mcpu=apple-m1 \
  -DIS_64BIT -DUSE_POPCNT -flto=full -DREP=1 -I. ../tools/eval_timing.cpp $(ls *.o | grep -v '^main.o$') -o eval_timing
./phalanx_evaltime < positions.fen;  src/eval_timing < positions.fen      # REP=200 for the second row
```

## 2. Searching: Stockfish's benchmark positions, 10 s each

The 43 positions of Stockfish 19's `bench` list (those without a move list, not already mate or stalemate),
10 seconds each. 41 positions were searched for the whole time by both (in 2, one engine found a mate and stopped).

| Engine | Nodes per second | Mean depth reached | Nodes per position |
|---|---|---|---|
| Phalanx BB | 2.29 M | 36.5 | 22.9 M |
| Phalanx XXV | 1.79 M | 20.7 | 18.8 M |

Time to reach a depth (median over the positions; depths both engines reached in at least 90 % of them):

| Depth | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 | 16 |
|---|---|---|---|---|---|---|---|---|---|
| Phalanx XXV | 30 ms | 60 ms | 120 ms | 210 ms | 450 ms | 550 ms | 1,040 ms | 1,810 ms | 2,750 ms |
| Phalanx BB | 4 ms | 5 ms | 7 ms | 9 ms | 14 ms | 24 ms | 43 ms | 70 ms | 93 ms |
| Phalanx BB sooner by | 8× | 12× | 17× | 23× | 32× | 23× | 24× | 26× | 30× |

"Depth" is each engine's own nominal depth. The two searches do not spend the same effort per ply (Stockfish's
prunes and reduces much more), so the depth ratio overstates the gain; the tournament result is the honest measure
of what the deeper search is worth. (Timings of a few hundredths of a second vary from run to run: the run before the
pattern rewrite gave the original 370 / 920 / 3,800 ms at depths 12 / 14 / 16.)

## 3. Tactics: Win at Chess (WAC), 5 s each

The 300 positions of *Win at Chess* (Fred Reinfeld, 1958), in the revised `wacnew.epd` of the Arasan repository
(<https://github.com/jdart1/arasan-chess/blob/master/tests/wacnew.epd>, 300 lines, SHA-256
`9bfb7b42cf5bbc7f3d60ff767ca3be460e0ae4d9110ef9a71ddf0bd7071d4d46`, taken 2026-12-11). A position counts as solved
when the move the engine shows at that moment is the key move.

| Engine | 0.1 s | 0.25 s | 0.5 s | 1 s | 2 s | 5 s |
|---|---|---|---|---|---|---|
| Phalanx XXV | **272** | **281** | **285** | **288** | **294** | **296** |
| Phalanx BB | 248 | 260 | 268 | 272 | 283 | 286 |

Speed on the 222 positions both searched for the whole 5 s: Phalanx BB 1.95 M nodes per second, depth 29.6; Phalanx
XXV 1.74 M, depth 19.4. Depth 12 was reached after a median 14 ms against 200 ms, depth 16 after 101 ms against
1,200 ms. (Before the pattern rewrite: 283 against 295 solved at 5 s.)

**Here the original wins.** With the move each engine played at the end of its search, 9 positions are solved only by
the original and none only by Phalanx BB. Stockfish 19 (3 s per move, searching only the move chosen) judged the moves
Phalanx BB chose instead:

| | Positions (WAC number) |
|---|---|
| Phalanx BB's move also wins clearly (Stockfish: +5.0 pawns or more), only not the book's move | 7 (049, 131, 145, 190, 226, 229, 247) |
| A real miss: a mating attack let go (Stockfish −1.6 and 0.0, instead of mate) | 2 (055, 163) |

The likely reason is the search, not the evaluation (the two evaluations are the same): Phalanx's search extends
checks, recaptures, pawn pushes and entries into pawn endgames generously (`evaluate.c`, `CHECK_EXTENSIONS` and the
others), so a forcing sacrifice a few moves deep is seen quickly, while Stockfish's search reduces and prunes such
lines harder and needs more time on some of them. In games the deeper search wins by far (+880 Elo); in this old
tactics test the original keeps an edge.

Commands:

```
python3 tools/speed_compare.py run src/phalanx-bb <phalanx-xxv> bench.fen 10 bench10.jsonl 2
python3 tools/speed_compare.py run src/phalanx-bb <phalanx-xxv> wacnew.epd 5 wac5.jsonl 2
python3 tools/speed_compare.py report bench10.jsonl wac5.jsonl
```

(`speed_compare.py` needs python-chess; the last argument is the number of positions searched at once, here 2.)
