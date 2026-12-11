# Purpose of Phalanx BB

## 1. The idea

Phalanx's character lives in its **evaluation**: twenty years of hand-written chess knowledge (king safety with
attack counts, hung pieces, pins, outposts, the stonewall plan, pawn storms after opposite castling, rook and
queen terms, special endgame knowledge). That knowledge is what makes it play like a human — sharp, active, a
little reckless — and it is also why it is slow and weak: a 1990s search and an expensive evaluation reach only
depth 9 or so in a blitz game ([phalanx-history.md](phalanx-history.md) §5).

Phalanx BB keeps the knowledge and replaces everything around it:

1. **Keep the evaluation exactly.** Every position gets the score the original Phalanx XXV's `static_eval()` gives
   it — not an approximation, not a re-tuned copy. Phalanx's tables are copied verbatim from its source; its code
   is rewritten term by term; its oddities are kept ([how-the-evaluation-is-kept.md](how-the-evaluation-is-kept.md)).
2. **Make it fast.** The same values computed on bitboards: 1.48 times as many nodes per second as the first,
   straightforward version that called Phalanx's own code ([versions.md](versions.md)).
3. **Give it a modern search.** Stockfish 19's: multi-threaded, with Syzygy tablebase support; in our tests worth
   hundreds of Elo for the same evaluation ([strength.md](strength.md)).
4. **Make it usable.** UCI, so it runs in every current GUI and tournament manager; a plain Makefile for Linux,
   macOS, Windows and the BSDs ([building.md](building.md)).
5. **No neural network, anywhere.** Stockfish 19 evaluates with NNUE; here that code is gone — not switched off,
   removed — so the engine's play comes only from Phalanx's knowledge and Stockfish's search
   ([changes-from-stockfish.md](changes-from-stockfish.md)).

## 2. What it is for

* **Playing and sparring** against a hand-crafted evaluation with a recognisable, human-like style, at a much
  higher level than the original.
* **Studying hand-crafted evaluation.** Phalanx BB came out of a study of how close classical evaluations come
  to Stockfish's NNUE when they are given Stockfish's search (Stockfish 15.1's classical evaluation, Crafty 25.6 and
  Phalanx XXV were all put behind Stockfish 19's search and measured in tournaments). A faithful, fast Phalanx is a
  fixed reference for that kind of work: one can change one term and know that everything else is still Phalanx.
* **A base for others.** The evaluation is now a single C++ file on Stockfish's `Position`
  (`src/phalanx/phalanx_eval.cpp`, about 2,000 lines). It is easy to read side by side with Phalanx's `static.c`, easy
  to port, and verified by tools anyone can run (`tools/check_eval.py`).

## 3. What it is not

* **Not a stronger Phalanx evaluation.** Nothing was tuned or added. Any change to what the evaluation computes
  belongs in a separately named variant, so that "Phalanx BB" always means Phalanx's knowledge, unchanged.
* **Not Phalanx's program.** The search, time management, opening book, learning, easy levels and xboard interface
  of Phalanx are not used. The engine plays differently from Phalanx XXV because it searches far deeper and
  differently; what is the same is how it judges a position.
* **Not Stockfish.** Without NNUE, and with an evaluation from 2016, it is about as far below Stockfish 19 as other
  strong hand-crafted engines are ([strength.md](strength.md)).

## 4. Why "BB"

"BB" stands for both **BitBoard** and **Bitboard Banksia**. BitBoard: what makes this version is Phalanx's
evaluation computed on bitboards instead of its 10×12 mailbox, with exactly the same values. Banksia: the name of
Nguyen Pham's chess software (the Banksia GUI and the Banksia tournament manager, which played all the test games),
marking this line of work. The extra letters keep it apart from the original Phalanx and from other people's Phalanx
versions (there was already a "Phalanx Reborn" in 2006). Anyone may build on Phalanx BB under the GPL; a derived
engine should take a name of its own.
