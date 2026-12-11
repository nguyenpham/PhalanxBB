# Strength

All games were played by the **Banksia** tournament manager on one Apple M1 Pro computer, 1 thread per engine,
64 MB hash, no pondering, openings from the **UHO 4060 v4** book (each opening played twice, colours reversed).
"±" is the 95 % confidence interval. The round-robin ratings are maximum-likelihood fits of all games (BayesElo-type,
with White advantage and draw parameters); the match results are Elo from the score with pentanomial errors.

## 1. Same evaluation, faster: the three versions (December 2026)

200 games per match, 5 s + 0.05 s per game. All three versions give the same value on every position, so these
matches measure **only speed** (in-game nodes per second in brackets).

| Match | W / D / L (first engine) | Score | Elo |
|---|---|---|---|
| PhalanxBB (2.19 M nps) vs the old bridge (1.65 M nps) | 70 / 109 / 21 | 62.3 % | **+87 ± 30** |
| PhalanxBB (2.16 M) vs PhalanxMB (1.91 M) | 57 / 102 / 41 | 54.0 % | **+28 ± 33** |
| PhalanxBB (2.03 M) vs Stockfish 19 search + Crafty 25.6's evaluation (2.59 M) | 59 / 46 / 95 | 41.0 % | **−63 ± 40** |

About +90 Elo for 33 % more speed at this short time control. Earlier (November 2026, 40 games, 10 s + 0.1 s) the
old bridge lost to Stockfish's search with Crafty's evaluation 15.5–24.5 (−79 Elo); PhalanxBB has closed part of
that gap, and the rest is the evaluation itself.

## 2. Stockfish's search vs Phalanx's own (November 2026)

Round robin of seven engines, 40 games per pair, 10 s + 0.1 s, 840 games, ratings with **Stockfish 19 = 0**:

| # | Engine | Elo | ± | Score |
|---|---|---|---|---|
| 1 | Stockfish 19 (NNUE) | 0 | — | 92.7 % |
| 2 | Stockfish 19 search + Stockfish 15.1's classical evaluation | −326 | 89 | 75.0 % |
| 3 | Stockfish 15.1 (classical evaluation) | −367 | 90 | 72.7 % |
| 4 | Stockfish 19 search + Crafty 25.6's evaluation | −769 | 116 | 46.5 % |
| 5 | **Stockfish 19 search + Phalanx XXV's evaluation (old bridge)** | **−852** | 121 | 41.2 % |
| 6 | Crafty 25.6 | −1260 | 157 | 19.6 % |
| 7 | **Phalanx XXV** (original program) | **−1762** | 215 | 2.3 % |

Head to head: **Stockfish 19's search with Phalanx's evaluation beat the original Phalanx 39.5 – 0.5.** Behind
Stockfish's search Phalanx's evaluation gains about 900 Elo — more than Crafty's (about 490), because Phalanx's own
search was the weaker one. (The margins of the bottom engines are wide because they scored almost nothing.)

## 3. Round robin with the originals (December 2026)

Six engines, 140 games per pair (**2,100 games**), 10 s + 0.1 s, 2 games at a time, ratings with **Crafty 25.6 (original) = 0**: Phalanx BB (Stockfish 19's search + PhalanxBB), PhalanxMB and the old bridge behind the same search, the original Phalanx XXV and Crafty 25.6 (no book, no learning), and Stockfish 19's search with Crafty's evaluation. Played 2026-12-11.

| # | Engine | Elo | ±95 % | Games | Score |
|---|---|---|---|---|---|
| 1 | SF19 search + Crafty 25.6 eval | +590 | 52 | 700 | 74.6 % |
| 2 | **Phalanx BB** (SF19 search + PhalanxBB) | +526 | 49 | 700 | 69.4 % |
| 3 | SF19 search + PhalanxMB | +496 | 49 | 700 | 66.1 % |
| 4 | SF19 search + Phalanx XXV eval (old bridge) | +467 | 48 | 700 | 63.5 % |
| 5 | Crafty 25.6 (anchor) | 0 | — | 700 | 23.4 % |
| 6 | Phalanx XXV | −414 | 64 | 700 | 3.1 % |

Score of the row engine against the column engine (140 games per pair):

| | 1 | 2 | 3 | 4 | 5 | 6 |
|---|---|---|---|---|---|---|
| 1. SF19 + Crafty eval | x | 81.5 | 85 | 83 | 135.5 | 137.5 |
| 2. Phalanx BB | 58.5 | x | 74 | 81.5 | 133.5 | 138 |
| 3. PhalanxMB | 55 | 66 | x | 76.5 | 126 | 139 |
| 4. Old bridge | 57 | 58.5 | 63.5 | x | 129 | 136.5 |
| 5. Crafty 25.6 | 4.5 | 6.5 | 14 | 11 | x | 127.5 |
| 6. Phalanx XXV | 2.5 | 2 | 1 | 3.5 | 12.5 | x |

The "±" is against the anchor. Between two neighbours, read the pair's own score instead (140 games: about ±45 Elo
at 95 %): Phalanx BB beat PhalanxMB 74–66 (+20) and the old bridge 81.5–58.5 (+58); PhalanxMB beat the old
bridge 76.5–63.5 (+32). So the same evaluation, only faster, is about **+60 Elo** over the old bridge at 10 s + 0.1 s
— less than the +87 ± 30 of §1 at 5 s + 0.05 s, as expected: speed counts for less with more time. Stockfish's search
with Crafty's evaluation stays on top (+64 in the ratings, 81.5–58.5 against Phalanx BB head to head), and Stockfish's search lifts Phalanx's
evaluation **about 940 Elo** above the original Phalanx XXV (+526 vs −414), Crafty's about 590.

Terminations: 1,650 mates, 292 repetitions, 86 insufficient material, 42 fifty-move rule, 18 stalemates, 12
adjudications; **no time loss, no crash**. White advantage fitted 64 Elo, draw parameter 2.72.

## 4. Round robin with the faster Phalanx BB (December 2026)

Phalanx BB as released after the evaluation patterns and the pawn cache ([versions.md](versions.md); about 1.33×
the speed of the engine in §3, same values), against the original Phalanx XXV and Crafty 25.6, Stockfish 19's search
with Crafty's evaluation, and Stockfish 15.1 with its classical evaluation (`Use NNUE` false). Five engines, 200 games
per pair (**2,000 games**), 10 s + 0.1 s, 1 thread, 64 MB hash, UHO openings each played with both colours, ratings
with **Crafty 25.6 = 0**. Played 2026-12-11/12; no time losses.

| # | Engine | Elo | ±95 % | Games | Score |
|---|---|---|---|---|---|
| 1 | Stockfish 15.1 (classical evaluation) | +901 | 71 | 800 | 94.1 % |
| 2 | **Phalanx BB** | **+519** | 55 | 800 | 63.8 % |
| 3 | SF19 search + Crafty 25.6 eval | +509 | 55 | 800 | 63.7 % |
| 4 | Crafty 25.6 (anchor) | 0 | — | 800 | 24.6 % |
| 5 | Phalanx XXV | −361 | 56 | 800 | 3.8 % |

Score of the row engine against the column engine (200 games per pair):

| | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| 1. Stockfish 15.1 | x | 171 | 183.5 | 198.5 | 200 |
| 2. Phalanx BB | 29 | x | 97.5 | 191.5 | 192.5 |
| 3. SF19 + Crafty eval | 16.5 | 102.5 | x | 193 | 197.5 |
| 4. Crafty 25.6 | 1.5 | 8.5 | 7 | x | 180 |
| 5. Phalanx XXV | 0 | 7.5 | 2.5 | 20 | x |

* Phalanx BB scores 192.5 of 200 against the original Phalanx XXV: about **+880 Elo** with the same evaluation.
* Phalanx BB and Stockfish's search with Crafty's evaluation are now **level**: +66 =63 −71 head to head (−9 Elo,
  95 % from −49 to +31). In §3 the slower Phalanx BB scored 58.5 of 140 against it.
* Stockfish 15.1's classical evaluation, the strongest hand-crafted evaluation of its time, stays about 380 Elo above.
