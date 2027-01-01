# Three versions: the old bridge, PhalanxMB, PhalanxBB

Phalanx's evaluation was put behind Stockfish 19's search three times, each faster than the one before, and each
giving **the same value on every position** (all three search exactly 3,126,235 nodes in `bench`). Phalanx BB
is the third, PhalanxBB, without everything else the research engine contained. The first two are described here
because they explain where the time went and how the final version was checked.

All speeds: 1 thread, `bench` (16 MB hash, depth 13, Stockfish's 47 positions), Apple M1 Pro, best of 5 interleaved
runs; nodes per second (nps).

## 1. The old bridge (November 2026)

The research engine called Phalanx's own C code unchanged. On every evaluation it

1. copied Stockfish's 64-square board into Phalanx's globals: cleared the 120-square board, put every piece, rebuilt
   the piece lists, the hash key and the material by scanning the board (Phalanx's `initbs()`), set castling, the
   50-move counter and the last captured piece;
2. called `static_eval()`, whose `score_position()` first rebuilds the mirrored board for Black from a template,
   then evaluates;
3. held a global mutex the whole time, because Phalanx keeps its position in global variables.

Profile: about 1.0 µs per evaluation, of which **0.38 µs (38 %) was only the board set-up**; the evaluation was
about two thirds of the engine's time (0.49 evaluations per node). Inside `score_position()` there is no hot spot —
the largest single line took 2.5 % — so the time is spread over hundreds of lines of chess knowledge. An evaluation
cache would not help: Stockfish's transposition table already stores static evaluations, and only 0.03 % of
evaluations repeated a recent position.

**1.42 M nps.** With 3 threads: 0.60 M nps *in total* (the mutex serialises them) — usable with one thread only.

## 2. PhalanxMB: mailbox kept, incremental board (December 2026)

Goal: keep Phalanx's code and its mailbox board, remove the overhead around it.

* **The evaluation code is Phalanx's own text**, extracted by a script from `static.c`, `endgame.c`, `genmoves.c`
  (`score_position()`, `onepawn()`, `pawns()`, `e_mp()`, `e_nb()`, `e_rpr()`, `see()`), with a handful of
  mechanical edits (each asserted to match exactly once): the functions become members of a C++ struct, `static`
  scratch variables become locals, the rebuild of the mirrored board is removed, `protected` (a C++ keyword) renamed.
* **One state per search thread** (Phalanx's globals become members): no mutex.
* **Lazy incremental board**: each call compares Stockfish's 64-byte board with the one seen at the previous call of
  the same thread (eight 64-bit XORs) and updates only the changed squares: Phalanx's board, the mirrored board, the
  piece lists (headed by the king, as Phalanx makes them) and the material. A bug — both kings moving between two
  distant positions, one landing on the other's old square — corrupted the lists in the first version; it was found
  by replaying 218,236 search positions through one state, compared with the old bridge, under AddressSanitizer.

**1.61–1.65 M nps (+14 %)**; per evaluation 678 ns instead of 887 ns (−24 %) on 505,879 consecutive search
evaluations. Much more with several threads (no mutex). The remaining time is Phalanx's evaluation itself, square
by square on the mailbox.

## 3. PhalanxBB: the evaluation on bitboards (December 2026) — Phalanx BB

Goal: compute the same values on Stockfish's bitboards ([how-the-evaluation-is-kept.md](how-the-evaluation-is-kept.md)):
attack sets and bit-sliced attacker counters instead of the per-square power table, popcount mobility, x-ray pins,
then bit tests instead of square reads in the per-piece code, king safety and hung pieces. No board of its own and
no state between calls.

| Step | nps | vs old bridge |
|---|---|---|
| first exact version (pass 1 on bitboards, pass 2 reading squares) | 1.75 M | +24 % |
| pass 2 on relative bitboards (bit tests instead of square reads); Stockfish's NNUE threat bookkeeping off | 1.85 M | +31 % |
| hung-piece loops visit only attacked pieces; king safety as bit tests; passed-pawn and outpost scans as precomputed spans | **2.10 M** | **+48 %** |
| patterns (2026-12-11): king safety as precomputed patterns (king-line rays, knight squares, bit-sliced attacker sums: no square walks, no `P[]` words); castling, queen and outpost tests on the attack sets; pawn neighbour patterns | see below | |

Phalanx BB with the patterns against the build before them, both built clean, `bench` (3,126,235 nodes each), 7 runs each taken in turns, with
other work on the computer, so the numbers are lower than above and only their ratio counts:

| | nps (median of 7) | runs |
|---|---|---|
| before the patterns | 1.80 M | 1.779 – 1.835 M |
| with the patterns | **2.24 M (+24 %)** | 2.202 – 2.284 M |

The evaluation alone (`tools/eval_timing.cpp`, [speed-vs-original.md](speed-vs-original.md) §1): before about
1,090 ns, after about 720 ns per call (−34 %); in an evaluation-only profile before, rebuilding `P[]` words took 21 %
and the king-safety walks most of the rest of `score_position()`. The values are unchanged: `bench` 3,126,235, the
searches from 4,915 game positions and 10,200 endgame positions 97,673,092 and 30,905,554 nodes as before, and
`tools/check_eval.py` equal on all 35,260 positions.

**Pawn cache** (2026-12-11, later the same day): Stockfish keeps no attack bitboards between moves (only the pieces,
the keys, the checkers and pinned pieces); keeping Phalanx's attack sets up to date in `do_move` would not pay, since
`bench` makes 3,139,060 moves for 1,527,657 evaluations (0.49 per move) and building the attack sets is about 6 % of an
evaluation. But Stockfish does keep a **pawn key** up to date, and the pawn code was about 40 % of the evaluation
(timed by leaving it out); 72.6 % of evaluations have the parent's pawns, and a 16K table hits 95.1 %. With the pawn
cache ([how-the-evaluation-is-kept.md](how-the-evaluation-is-kept.md) §2):

| | before | with the pawn cache |
|---|---|---|
| evaluation only, 4,000 positions × 200 (pawn structures found in the cache) | 670 – 718 ns | **505 – 544 ns (−26 %)** |
| evaluation only, 100,725 shuffled positions × 1 (mostly not in the cache) | 731 ns | 702 ns |
| `bench`, 9 runs each in turns, median | 2.27 M nps | **2.43 M (+7 %)** |
| `bench 16 1 16` (13,286,826 nodes, both), 5 runs each, median | 2.17 M nps | **2.33 M (+7.5 %)** |

Values unchanged: `bench` 3,126,235, the search checks 97,673,092 and 30,905,554 nodes, `check_eval.py` equal on all
35,260 positions.

What is left as square tests (evaluation-only profile after the patterns): the remaining `has(bb, j)` square tests of pass 2
(development, king shield, minor pieces; about 10 %), the file-by-file pawn-structure loop (about 7 %), and many
small terms; each would gain a few percent at most.

Profile of the last step: the evaluation about 50 % of the time, Stockfish's search the rest (move picking 16 %,
search 10 %, static exchange 3.5 %, hash table 2.7 %).

In tournament games (Banksia's statistics, 5 s + 0.05 s): **PhalanxBB 2.19 M nps against 1.65 M for the old bridge**
and 1.91 M for PhalanxMB.

## 4. From the research engine to Phalanx BB

The research engine (Stockfish 19 + several foreign evaluations, chosen by a UCI option) still loaded Stockfish's
network and carried all of its code. Phalanx BB is built from **pristine Stockfish 19** with PhalanxBB as its
only evaluation and every piece of NNUE code removed ([changes-from-stockfish.md](changes-from-stockfish.md)). Its
`bench` gives the same 3,126,235 nodes as the research engine's PhalanxBB, and the same values on all test
positions — it is the same evaluation behind the same search.

## 5. Releases

| Version | Date | Changes |
|---|---|---|
| 1.0 | 2026-12-11 | first release |
| 1.0.1 | 2027-01-02 | starts under GUIs that pass the original Phalanx's command-line options (Arena: `-l+ -t32768 -r900`): they are ignored; 1.0 exited. Search, evaluation and speed unchanged (`bench` 3,126,235) |
