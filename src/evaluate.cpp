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

#include "evaluate.h"

#include <algorithm>
#include <cassert>
#include <iomanip>
#include <sstream>

#include "phalanx/phalanx_eval.h"
#include "position.h"
#include "types.h"
#include "uci.h"

namespace Stockfish {

void Eval::init() { Phalanx::init(); }

int Eval::raw(const Position& pos) { return Phalanx::evaluate(pos); }

// Phalanx XXV's static_eval() for the side to move (exactly the original's value, src/phalanx/phalanx_eval.cpp),
// in Stockfish's units. Nothing else is added: no optimism, no rule-50 damping (Phalanx has its own), no blend.
Value Eval::evaluate(const Position& pos) {

    assert(!pos.checkers());

    const int v = Phalanx::evaluate(pos) * PhalanxScale / 100;

    // Guarantee evaluation does not hit the tablebase range
    return std::clamp(Value(v), VALUE_TB_LOSS_IN_MAX_PLY + 1, VALUE_TB_WIN_IN_MAX_PLY - 1);
}

std::string Eval::trace(Position& pos) {

    if (pos.checkers())
        return "Final evaluation: none (in check)";

    const int raw = Phalanx::evaluate(pos);
    Value     v   = evaluate(pos);
    v             = pos.side_to_move() == WHITE ? v : -v;

    std::stringstream ss;
    ss << "Phalanx evaluation     " << std::showpos << raw << " centipawns (side to move, Phalanx's units)\n";
    ss << std::showpoint << std::fixed << std::setprecision(2);
    ss << "Final evaluation       " << 0.01 * UCIEngine::to_cp(v, pos) << " (white side)\n";
    return ss.str();
}

}  // namespace Stockfish
