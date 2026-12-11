# Phalanx BB

<img src="icon/phalanx-bb-1024.png" alt="Phalanx BB icon" width="200" align="right">

**Phalanx BB** is a UCI chess engine: **Stockfish 19's search** with the **hand-crafted evaluation of Phalanx
XXV** (Dušan Dobeš), rewritten on bitboards so that it is fast, and kept **exactly** as the original computes it.

Phalanx is loved for its human-like, aggressive, "attractive" style, which comes from an evaluation full of chess
knowledge — and it was always weak and slow for the same reason: the knowledge is expensive, the program spends its
time evaluating, and its 1990s search cannot make up for it. Phalanx BB keeps the knowledge, number for number,
and gives it a modern search and a modern board representation.

| | Phalanx XXV (2016, original) | Phalanx BB 1.0 |
|---|---|---|
| Evaluation | Phalanx's own, on a 10×12 mailbox board | **the same values** on every position, computed on Stockfish's bitboards |
| Search | Phalanx's PVS, null move, simple LMR / ProbCut, single thread | Stockfish 19 (multi-threaded, Syzygy tablebases) |
| Protocol | xboard / WinBoard only | **UCI** |
| Neural network | none | none — every trace of Stockfish's NNUE is removed |
| Strength (1 thread, 10+0.1, Apple M1 Pro) | far below the hybrid: 0.5 / 40 against Stockfish 19's search with the same evaluation | see [docs/strength.md](docs/strength.md) |

The name: **BB** stands for both **BitBoard** — Phalanx's evaluation rewritten on bitboards, the heart of this
version — and **Bitboard Banksia**, marking this line of work (by Nguyen Pham, author of the Banksia chess GUI and the
Banksia tournament manager, which played every test game). It tells this engine apart from the original Phalanx and
from other people's Phalanx versions. Anyone may build on it under the GPL.

## Documents

| Document | What it covers |
|---|---|
| [docs/phalanx-history.md](docs/phalanx-history.md) | Phalanx: author, versions 1997–2016, where its source is, its licence, what players and testers say about it, its known problems (slow, heavy, weak, xboard only) |
| [docs/purpose.md](docs/purpose.md) | Why this project exists and what it does and does not try to do |
| [docs/how-the-evaluation-is-kept.md](docs/how-the-evaluation-is-kept.md) | How Phalanx's evaluation was moved to bitboards without changing one value: the mapping, the quirks kept on purpose, and the verification |
| [docs/versions.md](docs/versions.md) | The three versions built on the way: the old bridge, PhalanxMB (mailbox, incremental), PhalanxBB (bitboards, this engine) — designs and speeds |
| [docs/strength.md](docs/strength.md) | Tournament results (all games played by the Banksia tournament manager) |
| [docs/speed-vs-original.md](docs/speed-vs-original.md) | Speed against the original Phalanx XXV: one evaluation, nodes per second, time to depth, Win at Chess |
| [docs/building.md](docs/building.md) | Building on Linux, macOS, Windows and the BSDs; CPU targets; the bench signature; continuous integration |
| [icon/](icon/README.md) | The icon: 1024 px, and 128 px for a chess GUI |
| [docs/changes-from-stockfish.md](docs/changes-from-stockfish.md) | Exactly what was removed and changed in Stockfish 19 |

## Download

Ready-made binaries for Windows, Linux and macOS (x86-64 and ARM) are on the
[releases page](https://github.com/nguyenpham/PhalanxBB/releases), built and checked by GitHub Actions
([docs/building.md](docs/building.md) §4). For Windows and Linux on x86-64 take `x86-64-bmi2` on a recent PC
(Intel 2013+, AMD Zen 3+), otherwise `x86-64-popcnt`, or `x86-64` if neither runs.

## Building

```
cd src
make -j build                 # this computer's CPU; the engine is src/phalanx-bb
make -j build ARCH=x86-64-popcnt   # a portable x86-64 build (most PCs since 2009)
./phalanx-bb bench       # must end with "Nodes searched  : 3126235"
```

Windows: in an MSYS2 MinGW64 shell, the same commands (`phalanx-bb.exe`). All targets: `make help` and
[docs/building.md](docs/building.md).

## Using it

Phalanx BB speaks UCI: add it to any UCI chess GUI. Options are Stockfish's, minus the network ones:
`Threads`, `Hash`, `Clear Hash`, `Ponder`, `MultiPV`, `Skill Level`, `Move Overhead`, `nodestime`, `UCI_Chess960`,
`SyzygyPath`, `SyzygyProbeDepth`, `Syzygy50MoveRule`, `SyzygyProbeLimit`, `NumaPolicy`, `Debug Log File`.
Scores (`info ... score cp`) are **Phalanx's own centipawns** (a pawn = 100 as Phalanx counts it).

Console commands besides UCI: `bench`, `d` (board), `eval` (Phalanx's score of the current position), `perft`,
`compiler`, and `phalanxeval <file>` (Phalanx's score of every FEN in a file — used by `tools/check_eval.py`).

## Checking that the evaluation is Phalanx's

```
cc -std=gnu89 -D_GNU_SOURCE -DGNUFUN -O2 -w -I<Phalanx-XXV source> tools/phalanx_evalfen.c -o phalanx_evalfen
python3 tools/random_endgames.py endgames.epd            # needs python-chess; or use any FEN/EPD file
python3 tools/check_eval.py src/phalanx-bb ./phalanx_evalfen endgames.epd
```

`phalanx_evalfen` is the original Phalanx XXV compiled from its own source; `check_eval.py` compares both
programs on every position (it reported 35,260 of 35,260 equal on the test sets of [docs/how-the-evaluation-is-kept.md](docs/how-the-evaluation-is-kept.md)).
`tools/gen_tables.py <Phalanx-XXV source> --check` confirms that the evaluation's tables are Phalanx's, verbatim.

## Credits and licence

* **Phalanx** — Dušan Dobeš (1997–2000, 2014–2016), with José de Paula Rodrigues, Jim Ablett, Pascal Georges,
  Steven Atkinson and Fabrice Lecouvey. GNU GPL v2 or later (`src/phalanx/COPYING-Phalanx-GPLv2.txt`).
  <https://sourceforge.net/projects/phalanx/>
* **Stockfish 19** — the Stockfish developers (`AUTHORS`). GNU GPL v3. <https://github.com/official-stockfish/Stockfish>
* **Phalanx BB** — Nguyen Pham; the code was written by Claude Code (Opus 5.5, Anthropic) under Nguyen Pham's
  orders and supervision.

Phalanx BB is free software, distributed under the **GNU General Public License version 3** (`Copying.txt`);
Phalanx's licence ("version 2, or any later version") allows its use in a GPL v3 program.
