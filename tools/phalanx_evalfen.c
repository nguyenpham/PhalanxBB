/*
  phalanx_evalfen.c - the reference for tools/check_eval.py: reads FENs from stdin and prints the ORIGINAL Phalanx XXV's
  static_eval() for the side to move (centipawns), one line per FEN, the position set up by Phalanx's own FEN parser
  setfen(), with Totmat set as Phalanx's evaluate() / "score" command do. setfen() caps the half-move clock at 50;
  here G[Counter].rule50 gets the FEN's value uncapped, as Phalanx's search counts it.
  The file includes Phalanx's own sources, so it is compiled with them (GNU GPL v2 or later, like Phalanx):

    cc -std=gnu89 -D_GNU_SOURCE -DGNUFUN -O2 -w -I<Phalanx-XXV source folder> phalanx_evalfen.c -o phalanx_evalfen

  Timing (docs/speed-vs-original.md): add -O3 -DREP=<n> and the program prints no scores, only the time per
  static_eval() call, each position evaluated <n> times in a row (Phalanx XXV has no evaluation cache), and a checksum
  of the scores to compare with eval_timing.cpp:

    cc -std=gnu89 -D_GNU_SOURCE -DGNUFUN -O3 -w -DREP=1 -I<Phalanx-XXV source folder> phalanx_evalfen.c -o phalanx_evaltime

  Part of Phalanx BB (GNU GPL v3, Copying.txt).
*/
#ifdef REP
#include <time.h>
static double rep_ns = 0;
static long rep_count = 0, rep_sum = 0;
#endif
#include "bcreate.c"
#include "book.c"
#include "data.c"
#include "easy.c"
#include "endgame.c"
#include "evaluate.c"
#include "genmoves.c"
#include "hash.c"
#include "io.c"
#include "killers.c"
#include "learn.c"
#include "levels.c"
#include "moving.c"
#include "search.c"
#include "static.c"

const char initialpos[] = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

int main(void) {
  char line[512];
  initcache();
  initdist();
  while (fgets(line, sizeof line, stdin)) {
    int n = 0;
    char *f = line;
    if (strlen(line) < 10)
      continue;
    if (setfen(line)) {
      printf("error\n");
      continue;
    }
    /* the half-move clock is field 5 */
    for (n = 0; n < 4 && f; n++)
      f = strchr(f + 1, ' ');
    G[Counter].rule50 = f ? atoi(f + 1) : 0;
    Totmat = G[Counter].mtrl + G[Counter].xmtrl;
#ifdef REP
    {
      struct timespec a, b;
      long s = 0;
      int r;
      clock_gettime(CLOCK_MONOTONIC, &a);
      for (r = 0; r < REP; r++)
        s += static_eval();
      clock_gettime(CLOCK_MONOTONIC, &b);
      rep_ns += (b.tv_sec - a.tv_sec) * 1e9 + (b.tv_nsec - a.tv_nsec);
      rep_count++;
      rep_sum += s / REP;
    }
#else
    printf("%d\n", static_eval());
#endif
  }
#ifdef REP
  printf("Phalanx XXV: %ld positions, %.1f ns per evaluation, checksum %ld\n", rep_count, rep_ns / rep_count / REP, rep_sum);
#endif
  return 0;
}
