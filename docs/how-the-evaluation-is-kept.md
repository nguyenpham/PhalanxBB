# How Phalanx's evaluation is kept exactly

**Rule:** for every position, Phalanx BB's evaluation returns the number the original Phalanx XXV's
`static_eval()` returns — the same integer, not a close one. Speed may change; values may not. Anything that
changes a value is a different engine and needs a different name.

This page explains how the evaluation was moved from Phalanx's mailbox board to Stockfish's bitboards under that
rule, which oddities of the original are kept on purpose, and how it was (and can be) verified.

## 1. What is taken from Phalanx

| Phalanx XXV (C, `static.c`, `evaluate.c`, `endgame.c`, `genmoves.c`, `data.c`) | Phalanx BB (`src/phalanx/`) |
|---|---|
| `static_eval()`: material + `score_position()`, both scaled down in the last 24 plies before the 50-move rule | `Phalanx::evaluate(pos)` — the same formula |
| `score_position()` with its helpers `pawns()`, `onepawn()`, `e_mp()`, `e_nb()`, `e_rpr()` (special endgames) and `see()` (static exchange) | rewritten term by term in `phalanx_eval.cpp`, comments `Phalanx:` quote the original lines |
| every read-only table (piece-square tables, mobility, pawn tables, king-storm tables, outposts, endgame tables, directions, values) | `phalanx_tables.inc`, **copied verbatim** by `tools/gen_tables.py` from Phalanx's source (only `static const` added and the table `m` renamed `hung_m`); `gen_tables.py <source> --check` proves it |
| not used: `evaluate()` (search-level: draw tests, hash, extensions), `approx_eval()` (Phalanx's lazy evaluation inside its search), the static-eval cache (disabled in XXV) | — |

Units: Phalanx counts a pawn as 100; Stockfish 19's search margins expect its own scale (a pawn ≈ 208), so the
search sees `Phalanx's value × 208 / 100` (`Eval::PhalanxScale`). The scores printed to the GUI are converted back
to Phalanx's centipawns. No optimism, no blend, no damping of Stockfish's is added.

## 2. From the mailbox to bitboards

Phalanx keeps a 10×12 board `B[120]` (square = 21 + file + 10·rank, border squares hold 3) with piece lists. Each
evaluation runs in two passes:

**Pass 1** fills a "power table" `P[j]` for every square: bits 0–4 say which White piece types (pawn, knight,
bishop, rook, queen) attack the square, bits 5–7 count the White attackers (+0x20 each; a carry spills into bit 8),
bits 8–12 and 13–15 the same for Black (+0x2000 each). In Phalanx BB:

* per side and piece type, one **attack bitboard** (Stockfish's attack generators);
* per side, a **bit-sliced 4-bit counter** of attackers on all 64 squares at once (carry-save additions of each
  piece's attack set, pawns as two sets);
* `Pw(s)` rebuilds the exact `P[s]` word only for squares the evaluation reads:
  `(White masks | White count << 5 | Black masks << 8) + (Black count << 13)`. Because Phalanx does all White
  updates before the Black ones, this equals its sequence of `|=` and `+=` — even the overflow of 8+ attackers into
  the Black pawn bit, which never happens in a game but is reproduced anyway.

**Mobility** becomes popcounts, derived from Phalanx's ray walks: knight `popcount(attacks & ~own pawns & ~squares
attacked by enemy pawns)`; bishop `empty + own + 2 × enemy − own blocked pawns` (Phalanx counts 4 + steps per ray,
−1 if a ray ends on an own piece or the edge, −1 more if it ends on the edge or on an own pawn with a piece in
front); rook `empty + enemy`.

**Pins**: an enemy piece hit by a slider, with — behind it on the same line — an enemy queen/king (for a bishop or
rook) or king (for a queen): `attacks(slider, target, occupancy) & line(slider, target) & occupancy`, as Phalanx's
`pin[]` scan.

**King safety** as precomputed patterns, no square walk and no `P[]` word (since 2026-12-11). Phalanx walks the
eight lines from each king square by square and reads `P[]` on every square; the same tests are set operations on
the attack sets and on the bit-sliced counters (`count & 7` is the three low counter bits, which is what Phalanx's
3-bit field holds):

* the king steps: the attackers of all eight squares at once as `popcount(steps & c0) + 2 × popcount(steps & c1)
  + 4 × popcount(steps & c2)`; the undefended attacked steps (`+1` each), and among them those with two or more
  attackers one of which is a queen (`+2`);
* the line beyond an empty step: `KRay[king][i]` (precomputed from Phalanx's own 10×12 steps) intersected with the
  rook or bishop attacks from the king square gives exactly the squares Phalanx walks — up to the first piece, which
  is included unless it is the enemy's; `+2` if one of them is undefended and attacked by an enemy queen/rook (rook
  lines) or queen/bishop (bishop lines);
* the knight squares: `KKnight[king]` holds the knight square of every direction whose king step is on the board
  (Phalanx tests it only inside that test), so `2 × popcount(KKnight & not enemy & enemy knight attacks & undefended)`.

**Castling, the queen's safety, the outpost pawn's defenders** read single fields of `P[]`; they are now bit tests on
the attack sets and counters (`P & 0xFF00` = a Black attacker, or the carry of 8+ White attackers into bit 8;
`P & 0x00FF` = a White attacker; `(P & 0xFF) / 0x20` = White count & 7; `P >> 13` = the Black count).
**Hung pieces and pins** still rebuild `Pw()`, but only on attacked pieces and pinned pieces; a superset of the
squares where Phalanx's condition can be true is visited, the condition itself is unchanged.

**Pass 2** evaluates White on `B` and Black on a **mirrored board** (ranks flipped, colours swapped). Here it is a
C++ template on the side; `rb<Us>(j)` and relative bitboards give exactly what Phalanx's mirrored board holds, so
the code keeps Phalanx's 10×12 square numbers and can be read line by line against `static.c`. Passed-pawn and
outpost scans use precomputed "span" masks of the ranks in front, and the pawn's neighbour tests precomputed
patterns per square (`NbSide` = j ± 1, `NbBack` = j − 9 / j − 11, `NbFront` = j + 9 / j + 11, `NbFront2` = j + 19 /
j + 21, built from Phalanx's 10×12 steps so the board's edge gives no bit, as Phalanx's border never holds a pawn):
"a supporting pawn" is one AND, the attack balance of a blocked pawn two popcounts.

**The pawn cache** (since 2026-12-11). Of Phalanx's pawn code, most depends only on where the pawns stand, and the pawns
change in few moves (in Stockfish's `bench`, 72.6 % of the evaluated positions have the same pawns as the position
before; a 16,384-entry table finds 95.1 % of them). Each pawn's contribution is therefore split into two sums:

* **pawn-only, kept per thread** in a table found by Stockfish's pawn key (which `do_move` updates on every move):
  Phalanx's `pf[]`, `lpf`, `rpf` and pawn count; the sets of passed pawns, of backward pawns (the pawn-only test) and
  of pawns with an attack balance `ata` of 0, −1, −2; the sums of the chain bonus, of the pawn-only outpost terms, of
  the three pawn tables (`pmpb`, `qstormtable`, `kstormtable`), the number of pawns on rank 4+ on files a–b and g–h;
  and for the pawn-structure file loop the number of doubled files and the isolated-pawn penalty written as
  `A + B·(enemy knights) + C·(own bishops)` (Phalanx's `pen` is linear in both), plus the isolated files without an
  enemy pawn;
* **computed on every call**, for the pawns concerned only: passed pawns (the square in front, `see()`, rooks behind,
  king distances), backward pawns and isolated open files (the enemy rooks), blocked pawns (a piece in front), weak
  pawns that are not blocked (two popcounts and the bishop colour), pawns on outpost squares (the attacker count),
  and the storm / castling / development choices, which select among the cached sums.

The entry stores both sides' pawn bitboards and is used only when they are equal to the position's, so a key
collision can never change a value; the table belongs to the thread that searches, so threads never share an entry.
Because Phalanx adds every term into `mr` / `er` and nothing reads them in between, the split gives the same totals.

`see()`: Phalanx's static exchange evaluator, run on the relative board with the moving piece's square read as empty
— exactly the board Phalanx passes.

## 3. Oddities kept on purpose

A faithful port keeps what the original really does, including what looks like a slip:

* **Black's "c2–c4 against the stonewall" term reads the real board's `B[D4]`**, not the mirrored square.
* **The outpost-pawn term indexes the real power table `P[]` with Black's mirrored square.**
* **The queen term reads `P >> 8` for White and `P[Th[sq]] & 0xFF` for Black.**
* **Distances are `unsigned`** like Phalanx's `tdist`: `onepawn()` tests `dist.max - wtm > 1`, which is *true* by
  unsigned wrap-around when `max` is 0. With small unsigned fields that promote to `int` the result changes; a KPK
  position differed in the first version until the fields were made `unsigned` (found by the checks below).
* **The `Know` record** (`tknow`) keeps Phalanx's field types (`short`, `signed char`, `unsigned char`), because
  some terms overflow or truncate exactly as in C.
* **Development**: the side to move gets 2 less development bonus, as in Phalanx.
* **Draw score** is 0, as Phalanx's `static_eval()` sees it.
* **The piece captured by the last move** matters in one place (minor piece against minor piece: a draw unless the
  last move captured); it is Stockfish's `captured_piece()`.

## 4. Verification

Two kinds of checks, with Stockfish's search positions and with the original program.

**During searches**, in the research build that had both: every single evaluation made by the bitboard version was
also made by Phalanx's own C code (a bridge that copies the position onto Phalanx's board and calls `static_eval()`),
and the program stopped on the first difference.

| Search | Nodes | Result |
|---|---|---|
| `bench` (Stockfish's 47 positions, depth 13) | 3,126,235 | no difference |
| 4,915 positions from real games (every 250th of a 1.2 M-position collection), 20,000 nodes each | 97,673,092 (> 40 M evaluations) | no difference |
| 10,200 random positions of 34 special material sets (`tools/random_endgames.py`), 3,000 nodes each | 30,905,554 | no difference |

**Against the original program** (`tools/check_eval.py`: Phalanx BB's `phalanxeval` command against
`tools/phalanx_evalfen.c`, the original Phalanx XXV compiled from its own source, positions set up by Phalanx's own
FEN parser):

| Positions | Result |
|---|---|
| 20,145 positions from real games (every 61st of the collection) | **20,145 of 20,145 equal** |
| 4,915 positions from real games (the search set above) | **4,915 of 4,915 equal** |
| 10,200 special-endgame positions: KPK, KBPK, KNPK, KNNK, KNKN, KBKN, KRPKR, pawn endings, KQK, three queens, promoted pieces, … | **10,200 of 10,200 equal** |

The two bugs of the first version (a board offset of one rank; the unsigned distance of §3) were both found by
these checks and fixed before any game was played.

**The bench signature.** Because the search and the evaluation are deterministic, `phalanx-bb bench` must
print **`Nodes searched : 3126235`** on every computer, compiler and CPU target (checked on Apple clang, GCC 15,
and x86-64 / POPCNT / BMI2 builds; the CI checks Linux, macOS and Windows builds). The research engine with the
original Phalanx code inside Stockfish 19's search printed the same number: the same evaluation, the same search.

## 5. Checking it yourself

```
# the original Phalanx XXV, compiled from its source (phalanx-XXV-source.tgz from SourceForge)
cc -std=gnu89 -D_GNU_SOURCE -DGNUFUN -O2 -w -I<Phalanx-XXV> tools/phalanx_evalfen.c -o phalanx_evalfen
# test positions: special endgames (python-chess needed), or any FEN / EPD file
python3 tools/random_endgames.py endgames.epd
python3 tools/check_eval.py src/phalanx-bb ./phalanx_evalfen endgames.epd
# the tables are Phalanx's
python3 tools/gen_tables.py <Phalanx-XXV> --check
```

## 6. Changing the evaluation

If you change anything that alters a value — a weight, a term, a table — it is no longer Phalanx's evaluation:
give the engine another name (or a clearly marked variant) and say what changed. Changes that keep every value
(speed-ups) must pass `check_eval.py` on large position sets and keep the bench signature.
