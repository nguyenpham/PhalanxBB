# Changes from Stockfish 19

Phalanx BB starts from the release **Stockfish 19** (tag `sf_19`, commit `edb0d9db6731067ec50ce619ff372b463bc4dd5d`,
<https://github.com/official-stockfish/Stockfish>). The search, move generation, move ordering, time management,
transposition table, threads, NUMA handling, Syzygy probing, UCI loop and benchmark are Stockfish 19's, unchanged.
Everything that belongs to the neural network is **removed**, not disabled: about 10,600 lines of `src/` (counted against Stockfish 19).

## 1. Removed

| What | Where in Stockfish 19 |
|---|---|
| The NNUE: network, layers, feature sets (HalfKAv2_hm, threat features, pawn-pair features), feature transformer, accumulators and their caches, SIMD code | `src/nnue/` (whole folder) |
| Embedding the network in the binary | `src/incbin/` |
| Universal binaries (one executable with several CPU variants, each with its network) | `src/universal/`, the Makefile's universal and `macos-lipo` targets |
| Network download and checks | `scripts/net.sh`, `scripts/check_universal*.sh`, `scripts/get_native_properties.sh`, the Makefile's `net` target |
| The `EvalFile` option, network loading, verification, replication over NUMA nodes, `export_net` | `engine.h/.cpp`, `uci.cpp`, `search.h/.cpp`, `thread.h/.cpp` |
| Sharing the network between processes and NUMA nodes: shared memory, `NumaReplicated*` classes, the replication context (a plain `NumaConfig` remains for thread binding) | `shm.h`, `shm_unix.h`, `numa.h` |
| Per-move NNUE bookkeeping in `do_move`: dirty pieces, **threat features of every move** (`update_piece_threats`, 4.6 % of the engine's time), pawn-pair bitboards | `position.h/.cpp`, `types.h` (`DirtyPiece`, `DirtyThreat(s)`, `DirtyPawnPairs`, `Dirties`) |
| Accumulator push/pop per move, refresh-cache reset per game | `search.cpp` (`Worker::do_move`, `undo_move`, `clear`, `start_searching`) |
| Optimism (it only feeds the NNUE blend) | `search.cpp` (`iterative_deepening`), `search.h` |
| The win-rate model fitted to Stockfish's NNUE games (score normalisation, `UCI_ShowWDL`) | `uci.cpp` |
| `UCI_LimitStrength`, `UCI_Elo` (their Elo scale was measured for Stockfish) | `engine.cpp`, `search.h` (`Skill`) |
| Stockfish's 1,500-line Makefile, `CITATION.cff` | replaced by a 200-line Makefile ([building.md](building.md)) |

## 2. Added

| What | Where |
|---|---|
| Phalanx XXV's evaluation on bitboards and its tables | `src/phalanx/phalanx_eval.cpp`, `phalanx_eval.h`, `phalanx_tables.inc`, `COPYING-Phalanx-GPLv2.txt` |
| `Eval::evaluate(pos)` = Phalanx's value × 208 / 100, clamped to the non-tablebase range; `Eval::init()` | `evaluate.h/.cpp`, `main.cpp` |
| `eval` prints Phalanx's score; `phalanxeval <file>` prints Phalanx's score of every FEN of a file | `evaluate.cpp`, `uci.cpp` |
| Scores to the GUI in Phalanx's own centipawns (`to_cp`) | `uci.cpp` |
| Command-line options (`-l+ -t32768 -r900`, the original Phalanx's, which Arena passes) are ignored and the engine waits for UCI commands; Stockfish, and Phalanx BB 1.0, take them as one unknown command and exit | `uci.cpp` |
| Name and version ("Phalanx BB 1.0.1"), authors, help text | `misc.cpp`, `uci.cpp` |
| Tools: `gen_tables.py`, `check_eval.py`, `phalanx_evalfen.c`, `random_endgames.py` | `tools/` |
| CI on Linux, macOS, Windows | `.github/workflows/build.yml` |

## 3. Changed

* `Search::Worker::do_move` takes the moved piece from the board before the move (Stockfish took it from the NNUE's
  dirty-piece record) for the continuation histories — the same piece, so the same search.
* `Position::do_move` has no `Dirties` argument; `put_piece`, `remove_piece`, `move_piece`, `swap_piece` and
  `do_castling` no longer record threats.

## 4. What the evaluation does not change in the search

Stockfish 19's pruning and reduction margins were tuned for its NNUE's scale. They are kept as they are; the
evaluation is scaled (× 208 / 100) to Stockfish's units so that the margins mean about what they mean in Stockfish.
Re-tuning them for Phalanx's evaluation could gain strength; it would change the engine's search and is left for a
named variant.

The search with these changes is the same search as Stockfish 19's: the research engine (unchanged Stockfish 19
calling Phalanx's evaluation) and Phalanx BB search the same 3,126,235 nodes in `bench`.
