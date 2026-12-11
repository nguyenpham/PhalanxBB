# Phalanx: history, source, licence, reputation, problems

Facts collected in December 2026 from the sources listed at the end; quotes are verbatim.

## 1. Author and versions

Phalanx was written by **Dušan Dobeš**, a Czech student, as "my hobby project. It started in March 1997" (Dobeš on
rec.games.chess.computer, 16 July 1998, quoted by the Chess Programming Wiki). Copyright line of the last release:
"Copyright (c) 1997, 1998, 1999, 2000, 2014 Dusan Dobes".

| Version | Date | Notes (from Phalanx's own `HISTORY` file unless marked) |
|---|---|---|
| I | 1997-03-04 | "First version to play a legitimate game, it finally knows all rules." |
| II – IV | 1997 | killer heuristics, hash, null move, **king safety and hung-piece static evaluation**, piece lists, pinned pieces, weak pawns, trapped bishops/knights |
| V – XXI | 1997 – 1999 | the evaluation grows: outposts (with a reference to Nimzowitsch), outside passed pawns, the "stonewall" plan, pseudo-castling, rook and queen terms, learning file, tuned opening book |
| XXII | 2000-01-16 | the last version of the first period; Dobeš then stopped ("After the release of Phalanx XXII in 2000, the author ended active work", Chessengeria) |
| XXII "Reborn" | 2006 | revived by **José de Paula Rodrigues** with Jim Ablett (Windows builds), **Pascal Georges** (setboard, 2006) and **Steven Atkinson** (maintainer of the SourceForge project since 2010: millisecond timing, FEN e.p./50-move parsing, protover) |
| XXIII | 2014-10-20 | Dobeš returns: xboard protocol 2, `-n` (limit nodes per second), `-z` (randomise root moves), easy levels that use their time, endgame contempt |
| XXIV | 2014-12-24 | late move reductions, move-count pruning; "small but important changes in the static evaluation that improve endgame play: passed pawn, rook mobility, knight mobility" |
| **XXV** | **2016-05-01** | **the last release**: better time management, "simple ProbCut, tuned null move and LMR", "static evaluation bug fixes, several of them submitted by Fabrice Lecouvey"; "Version XXV retains the playing style of XXIV" (Dobeš, TalkChess, 2 May 2016) |

Phalanx XXII was also distributed on ChessBase's *Young Talents* CD (with Fritz 6) and is packaged by Debian,
Gentoo, openSUSE and the BSD ports.

## 2. Where the source is

* **SourceForge** project <https://sourceforge.net/projects/phalanx/> — release archives (Phalanx XXV:
  `Version XXV/phalanx-XXV-source.tgz`, 360,147 bytes, SHA-256
  `b3874d5dcd22c64626b2c955b18b27bcba3aa727855361a91eab57a6324b22dd`, the archive used here) and a Subversion
  repository with the history since 2006 (browse and check out at <https://sourceforge.net/p/phalanx/code/>; change log
  <https://sourceforge.net/p/phalanx/code/151/log/>). Project page <https://phalanx.sourceforge.net/> (old, 2006–2012 news).
* Debian's package sources (<https://sources.debian.org/src/phalanx/>) carry `README` and `HISTORY`.
* Unofficial mirrors exist, e.g. <https://github.com/scchess/Phalanx-XXIII> (one commit, archived 2021).

C, about 9,600 lines, GNU C + GNU make; `make` builds it. A **10×12 mailbox** board with piece lists; PVS with a
transposition table, null move, LMR, futility, ProbCut (XXV); the Chess Programming Wiki notes it "pioneered in
tapered eval".

## 3. Licence

> Phalanx is free software; you can redistribute it and/or modify it under the terms of the GNU General Public
> License as published by the Free Software Foundation; either version 2, or (at your option) any later version.
> — Phalanx XXV `README`

The `COPYING` file of Phalanx XXV (GPL v2) is kept as `src/phalanx/COPYING-Phalanx-GPLv2.txt`. "Or any later
version" lets Phalanx's code and tables be used in Phalanx BB, which is GPL v3 like Stockfish.

## 4. What people say about it

**A style of its own — human-like, aggressive, attractive.**

* "Phalanx's playing style is quite human-like" and at full strength "may be compared to a intermediate-to-strong
  club player" (José de Paula Rodrigues, phalanx.sourceforge.net; the same words in the Gentoo package).
* "Phalanx has a reputation for having an attractive playing style." (Chess.com forum, Phalanx XXIII thread, 2014)
* "Very very agressive. You cannot breath." (TalkChess user fern, Phalanx XXV thread, 2016)
* "Dynamic, creative, sharp style of play at the level of a very strong club player"; it "often ... tries to play
  actively, creatively and interestingly", "always offers a sharp chess move", is "fearless" and "does not always
  make the strongest moves" (Chessengeria, "Phalanx – Oldie Goldie", 2024).
* Easy levels that imitate human blunders ("the higher the number the more blunders it plays", Phalanx XXIII
  README) made it a favourite sparring partner; FICS bots ran it at 1643 (easy level 80) and 2357 (full strength
  at 10,000 nodes per second) (Dobeš, 2016).

**By design a "slow thinker".** Dobeš's stated aim, quoted by the project page: "The main aim is to write a slow
thinker with a lot of chess specific knowledge." The Chess.com thread repeats it: according to its author it is a
"slow thinker" with "lots of chess-specific knowledge".

## 5. Its problems

* **Weak for a modern engine.** CCRL 40/2 (archive of February 2020): **Phalanx XXV 2653 ± 12**, 2,433 games,
  rank about 131 — "only about a 2400+ elo engine" for the Chess.com poster (XXIII), "not for cutting-edge
  analysis". MCERL (2024): 2629.
* **Heavy, slow evaluation.** Every evaluation rebuilds a full attack table of the board (which pieces of which
  side attack every square, and how many), evaluates White on the board and Black on a second, mirrored board, and
  walks rays square by square for mobility, king safety and pins. Measured here (docs/versions.md): about 1 µs per
  evaluation on an Apple M1 Pro, 38 % of it just setting up Phalanx's board when the evaluation is called from
  another engine. The original program reached about 0.6 M nodes per second on a 2014 PC (Chess.com thread); in
  our short games (2 s + 0.1 s, Apple M1 Pro) it searched 2.05 M nodes per second but only **depth 9.3** on average,
  while the same evaluation behind Stockfish's search reaches about depth 22 (5 s + 0.05 s).
* **A 1990s search.** Even XXV's search (simple LMR and ProbCut added in 2014–2016) is far from modern pruning;
  much of the knowledge in the evaluation is wasted at depth 9.
* **Single-threaded.** No parallel search (the README advises stopping pondering "on a machine with one CPU").
* **xboard / WinBoard only, no UCI.** Asked for UCI in 2016, Dobeš answered "I'm not planning UCI support
  currently" and suggested adapters; Chessengeria notes that most GUIs lack the older xboard v1 support and does not
  recommend the Wb2Uci adapter. Windows builds had GUI quirks (hangs in Arena after book moves, fixed with `-o -`).
* **Easy levels** cover only about 850–1600 Elo by one user's estimate, with a confusing scale (Chess.com thread,
  TalkChess).

Phalanx BB addresses the speed, the search, the threads and the protocol, and leaves the evaluation — the
style — exactly as it is ([purpose.md](purpose.md)). It does not reproduce Phalanx's easy levels or opening book.

## Sources

* Phalanx XXV source archive: `README`, `HISTORY`, `COPYING` (SourceForge, see §2)
* Chess Programming Wiki, *Phalanx*: <https://www.chessprogramming.org/Phalanx>
* Chessengeria, *Phalanx – Oldie Goldie* (28 Jan 2024): <https://www.chessengeria.eu/post/phalanx-oldie-goldie>
* TalkChess, *Phalanx XXV* (Dobeš's release post, 2 May 2016): <https://www.talkchess.com/forum3/viewtopic.php?t=60019>
* Chess.com forum, *Phalanx Reborn... (Phalanx XXIII)* (2014): <https://www.chess.com/forum/view/chess-equipment/phalanx-rebornand-we-really-mean-it-this-time-phalanx-xxiii>
* CCRL 40/2, Phalanx XXV: <https://www.computerchess.org.uk/ccrl/402.archive/cgi/engine_details.cgi?print=Details+(text)&eng=Phalanx+XXV>
* Phalanx project page: <https://phalanx.sourceforge.net/>
* Gentoo package games-board/phalanx: <https://packages.gentoo.org/packages/games-board/phalanx>
* GitHub mirror of XXIII: <https://github.com/scchess/Phalanx-XXIII>
