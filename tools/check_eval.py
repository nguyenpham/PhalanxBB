#!/usr/bin/env python3
"""check_eval.py <phalanx-bb binary> <phalanx_evalfen binary> <positions file>

Checks that Phalanx BB's evaluation is exactly the original Phalanx XXV's: for every FEN of the file (one per
line; EPD lines work too), the engine's "phalanxeval" output (src/phalanx/, Phalanx's centipawns, side to move) is
compared with the original program's static_eval() (phalanx_evalfen.c, built from Phalanx XXV's own source).
Positions with the side to move in check are skipped (the engine never evaluates them). Exit status 0 when every
position matches. Part of Phalanx BB (GNU GPL v3)."""
import os, subprocess, sys, tempfile

engine, ref, posfile = sys.argv[1:4]
fens = [l.strip() for l in open(posfile) if '/' in l]

with tempfile.NamedTemporaryFile('w', suffix='.fen', delete=False) as t:
    t.write('\n'.join(fens) + '\n')
out = subprocess.run([engine], input=f'phalanxeval {t.name}\nquit\n', capture_output=True, text=True).stdout
os.unlink(t.name)
mine = [l.strip() for l in out.splitlines()[1:] if l.strip()]  # first line: the engine's name
assert len(mine) == len(fens), (len(mine), len(fens))

theirs = subprocess.run([ref], input='\n'.join(fens) + '\n', capture_output=True, text=True).stdout.split()
assert len(theirs) == len(fens), (len(theirs), len(fens))

checked = bad = 0
for f, m, t in zip(fens, mine, theirs):
    if m == 'none':
        continue
    checked += 1
    if int(m) != int(t):
        bad += 1
        if bad <= 10:
            print(f'DIFFERENT  {f}  Phalanx BB {m}  Phalanx XXV {t}')
print(f'{len(fens)} positions, {checked} evaluated (not in check), {checked - bad} equal, {bad} different')
sys.exit(1 if bad else 0)
