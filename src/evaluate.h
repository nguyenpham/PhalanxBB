/*
  Stockfish, a UCI chess playing engine derived from Glaurung 2.1
  Copyright (C) 2004-2026 The Stockfish developers (see AUTHORS file)

  Stockfish is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.

  Stockfish is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.

  You should have received a copy of the GNU General Public License
  along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// Phalanx BB: the evaluation is Phalanx XXV's static evaluation (src/phalanx/, docs/how-the-evaluation-is-kept.md)

#ifndef EVALUATE_H_INCLUDED
#define EVALUATE_H_INCLUDED

#include <string>

#include "types.h"

namespace Stockfish {

class Position;

namespace Eval {

// Phalanx's tables; called once at start-up
void init();

// The static evaluation of the position from the side to move's point of view, Stockfish's internal units:
// Phalanx's score in centipawns scaled by PhalanxScale / 100 (Phalanx's pawn = 100, Stockfish 19's pawn ~ 208)
constexpr int PhalanxScale = 208;
Value         evaluate(const Position& pos);

// Phalanx's own score for the side to move, in its centipawns (as the original's static_eval())
int raw(const Position& pos);

// "eval" command: Phalanx's score of the current position
std::string trace(Position& pos);

}  // namespace Eval

}  // namespace Stockfish

#endif  // #ifndef EVALUATE_H_INCLUDED
