#!/usr/bin/env python3
"""random_endgames.py <out.epd> [per-set] : random legal positions (default 300 per material set, fixed seed) for the
material sets that reach Phalanx's special endgame code (e_mp, e_nb, e_rpr, onepawn/pawns) and other rare paths
(promoted pieces, pawns on the 7th rank, many attackers), both sides to move, side to move not in check.
Test positions for tools/check_eval.py. Needs python-chess (pip install chess). Part of Phalanx BB (GNU GPL v3)."""
import random, sys
import chess

SETS = ['KPk', 'Kkp', 'KBPk', 'KNPk', 'Kkbp', 'Kknp', 'KBkp', 'KNkp', 'KPkb', 'KPkn', 'KNNk', 'Kknn', 'KNkn', 'KBkn',
        'KBkb', 'KNBk', 'Kknb', 'KRPkr', 'KRkrp', 'KRPPkr', 'KPPkp', 'KPPPkpp', 'KPPPPkppp', 'KPkp', 'KQk', 'KRk',
        'KQkr', 'KRBkr', 'KQQQkqq', 'KRRRBBNNkq', 'KQRRBBNNPPPPPPkqrrbbnnpppppp', 'KBBkp', 'KBPkb', 'KNPPkb']
rng = random.Random(20261211)
out, per = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 300
fens = []
for s in SETS:
    made = tries = 0
    while made < per and tries < per * 200:
        tries += 1
        b = chess.Board(None)
        sq = list(range(64)); rng.shuffle(sq)
        ok = True
        for ch in s:
            pt = chess.Piece.from_symbol(ch)
            while sq:
                x = sq.pop()
                if pt.piece_type == chess.PAWN and chess.square_rank(x) in (0, 7):
                    continue
                b.set_piece_at(x, pt); break
            else:
                ok = False
        if not ok:
            continue
        b.turn = rng.random() < 0.5
        if not b.is_valid() or b.is_check():
            continue
        fens.append(b.fen()); made += 1
open(out, 'w').write('\n'.join(fens) + '\n')
print(len(fens), 'positions')
