/*
  eval_timing.cpp - times Phalanx BB's evaluation (Phalanx::evaluate) per call, for comparison with the original
  Phalanx XXV's static_eval() timed by phalanx_evalfen.c built with -DREP (docs/speed-vs-original.md). Reads FENs from
  stdin, skips positions with the side to move in check (neither engine evaluates them), evaluates each position REP
  times in a row and prints the time per call and a checksum of the scores (equal to phalanx_evalfen's: the same
  values). Build after `make build` in src/, linking the engine's objects except main.o (flags as the Makefile's,
  here for Apple silicon):

    cd src && clang++ -std=c++17 -O3 -DNDEBUG -fno-exceptions -funroll-loops -mcpu=apple-m1 -DIS_64BIT -DUSE_POPCNT \
      -flto=full -DREP=1 -I. ../tools/eval_timing.cpp $(ls *.o | grep -v '^main.o$') -o eval_timing

  Part of Phalanx BB (GNU GPL v3, Copying.txt). Written by Claude Code (Opus 5.5) under Nguyen Pham's orders and
  supervision.
*/
#include <chrono>
#include <cstdio>
#include <iostream>
#include <string>

#include "attacks.h"
#include "evaluate.h"
#include "phalanx/phalanx_eval.h"
#include "position.h"

#ifndef REP
#define REP 1
#endif

using namespace Stockfish;

int main() {
    Attacks::init();
    Position::init();
    Eval::init();
    std::string line;
    double      ns    = 0;
    long        count = 0, sum = 0;
    while (std::getline(std::cin, line))
    {
        if (line.find('/') == std::string::npos)
            continue;
        StateInfo st;
        Position  pos;
        pos.set(line, false, &st);
        if (pos.checkers())
            continue;
        long s = 0;
        auto a = std::chrono::steady_clock::now();
        for (int r = 0; r < REP; r++)
        {
            s += Phalanx::evaluate(pos);
            asm volatile("" ::: "memory");  // keep every call
        }
        auto b = std::chrono::steady_clock::now();
        ns += std::chrono::duration<double, std::nano>(b - a).count();
        count++;
        sum += s / REP;
    }
    std::printf("Phalanx BB: %ld positions, %.1f ns per evaluation, checksum %ld\n", count, ns / count / REP, sum);
}
