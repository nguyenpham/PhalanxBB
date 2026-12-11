/*
  Phalanx BB - Phalanx XXV's static evaluation rewritten on Stockfish 19's bitboards
  (docs/how-the-evaluation-is-kept.md). It returns exactly Phalanx's static_eval(): in the research behind this
  engine it was compared with the original code on every evaluation of long searches, and tools/check_eval.py
  compares it with the original program on any set of positions. Only faster.

  Phalanx XXV is copyright (C) 1997-2016 Dusan Dobes, GNU GPL v2 or later (COPYING-Phalanx-GPLv2.txt); this rewrite
  uses its tables (copied from its source by tools/gen_tables.py into phalanx_tables.inc) and follows its code
  term by term. Stockfish is GNU GPL v3; Phalanx BB as a whole is distributed under the GNU GPL v3
  (Copying.txt). Written by Claude Code (Opus 5.5) under Nguyen Pham's orders and supervision.
*/
#ifndef PHALANX_EVAL_H_INCLUDED
#define PHALANX_EVAL_H_INCLUDED

namespace Stockfish {

class Position;

namespace Phalanx {

void init();
// Phalanx's static_eval() for the side to move, centipawns (pawn = 100)
int evaluate(const Position& pos);

}  // namespace Phalanx
}  // namespace Stockfish

#endif
