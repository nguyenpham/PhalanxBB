#!/usr/bin/env python3
"""speed_compare.py: Phalanx BB against the original Phalanx XXV on the same positions. Part of Phalanx BB (GNU GPL v3).

Usage:
  speed_compare.py run <phalanx-bb> <phalanx-xxv> <positions> <seconds> <out.jsonl> [workers]
  speed_compare.py report <out.jsonl> [<out.jsonl> ...]

run:     analyses every position of <positions> (FEN or EPD lines, e.g. WAC with "bm"/"am") for <seconds> with each
         engine, 1 thread, 64 MB hash. Phalanx BB is driven by UCI, Phalanx XXV by xboard ("analyze"), both through
         python-chess. Every info line is kept (depth, time, nodes, first PV move), one JSON line per position and
         engine. The two engines take turns on each position (which one starts alternates), so a busy or an
         efficiency core hits both alike; with several workers, positions are spread over them.
report:  per file: nodes per second (sum of nodes / sum of time), mean depth reached, time to reach the depths both
         engines reach, and for EPD with "bm"/"am" the positions solved by 1 s, 2 s, ... (the move shown at that time).
Needs python-chess (pip install chess).
"""
import json, queue, re, subprocess, sys, threading, time
from concurrent.futures import ThreadPoolExecutor
import chess, chess.engine

def load(path):
    out = []
    for line in open(path):
        line = line.strip()
        if '/' not in line:
            continue
        if ' bm ' in line or ' am ' in line or ' id ' in line:
            b, ops = chess.Board.from_epd(line)
            out.append((b.fen(), [m.uci() for m in ops.get('bm', [])], [m.uci() for m in ops.get('am', [])], ops.get('id', '')))
        else:
            out.append((chess.Board(line).fen(), [], [], ''))
    return out

def analyse(eng, fen, secs):
    board = chess.Board(fen)
    infos, t0 = [], time.monotonic()
    with eng.analysis(board, chess.engine.Limit(time=secs)) as an:
        for info in an:
            if 'depth' in info and 'pv' in info and info['pv'] and 'nodes' in info:
                infos.append({'d': info['depth'], 't': info.get('time', time.monotonic() - t0),
                              'n': info['nodes'], 'm': info['pv'][0].uci()})
    return infos

class Xboard:
    """Phalanx XXV in xboard "analyze" mode, stopped with "exit" after the given time (python-chess's xboard
    analysis does not stop Phalanx). Thinking lines: depth, score, time (centiseconds), nodes, PV ("Qg3-g6")."""
    LINE = re.compile(r'^\s*(\d+)\s+(-?\d+)\s+(\d+)\s+(\d+)\s+(\S+)')
    def __init__(self, path):
        self.p = subprocess.Popen([path, '-b-', '-l-', '-t', '65536'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1)
        self.q = queue.Queue()
        threading.Thread(target=lambda: [self.q.put(l) for l in self.p.stdout], daemon=True).start()
        self.send('xboard\nprotover 2\neasy\npost')
    def send(self, s):
        self.p.stdin.write(s + '\n'); self.p.stdin.flush()
    def sync(self, wait):
        """Lines that arrive until "pong" (sent after a ping); Phalanx answers ping only when not searching."""
        out, end = [], time.monotonic() + wait
        self.send('ping 7')
        while time.monotonic() < end:
            try:
                l = self.q.get(timeout=0.2)
            except queue.Empty:
                continue
            out.append(l)
            if l.startswith('pong'):
                break
        return out
    def analyse(self, fen, secs):
        board = chess.Board(fen)
        self.sync(5)
        self.send('new\nforce\npost\nsetboard ' + fen + '\nanalyze')
        time.sleep(secs)
        self.send('exit')
        lines = self.sync(30)
        infos = []
        for line in lines:
            m = self.LINE.match(line)
            if not m:
                continue
            mv = re.match(r'[KQRBN]?([a-h][1-8])[-x]([a-h][1-8])=?([QRBNqrbn]?)', m.group(5))
            try:
                u = (mv.group(1) + mv.group(2) + mv.group(3).lower()) if mv else board.parse_san(m.group(5)).uci()
            except ValueError:
                u = None
            infos.append({'d': int(m.group(1)), 't': int(m.group(3)) / 100, 'n': int(m.group(4)), 'm': u})
        return infos
    def quit(self):
        self.send('quit'); self.p.wait(10)

def run(bb, xxv, posfile, secs, outfile, workers=1):
    pos = load(posfile)
    def start():
        e1 = chess.engine.SimpleEngine.popen_uci(bb)
        e1.configure({'Hash': 64, 'Threads': 1})
        e2 = Xboard(xxv)
        return {'Phalanx BB': e1, 'Phalanx XXV': e2}
    def work(w):
        engines, rows = start(), []
        for i in range(w, len(pos), workers):
            fen, bm, am, pid = pos[i]
            order = ['Phalanx BB', 'Phalanx XXV'] if i % 2 == 0 else ['Phalanx XXV', 'Phalanx BB']
            for name in order:
                rows.append({'i': i, 'id': pid, 'fen': fen, 'bm': bm, 'am': am, 'engine': name,
                             'infos': analyse(engines[name], fen, secs) if name == 'Phalanx BB' else engines[name].analyse(fen, secs)})
                print(f'{i:4} {name:12} {rows[-1]["infos"][-1] if rows[-1]["infos"] else None}', flush=True)
        for e in engines.values():
            e.quit()
        return rows
    with ThreadPoolExecutor(workers) as ex:
        allrows = [r for rows in ex.map(work, range(workers)) for r in rows]
    with open(outfile, 'w') as f:
        for r in sorted(allrows, key=lambda r: (r['i'], r['engine'])):
            f.write(json.dumps(r) + '\n')

def report(paths):
    for path in paths:
        rows = [json.loads(l) for l in open(path)]
        by = {}
        for r in rows:
            by.setdefault(r['engine'], {})[r['i']] = r['infos']
        names = sorted(by)
        common = sorted(set.intersection(*(set(k for k, v in by[n].items() if v) for n in names)))
        secs = max(r['infos'][-1]['t'] for r in rows if r['infos'])
        # positions both engines searched to the end (no early mate; Stockfish's search shows depth 245 after a mate)
        full = [i for i in common if all(by[n][i][-1]['t'] >= 0.8 * secs and by[n][i][-1]['d'] < 200 for n in names)]
        print(f'## {path}: {len(common)} positions, about {secs:.1f} s each\n')
        print(f'Speed over the {len(full)} positions both searched for the whole time (no early mate):\n')
        print('| Engine | Nodes per second | Mean depth reached | Nodes per position |')
        print('|---|---|---|---|')
        for n in names:
            N = sum(by[n][i][-1]['n'] for i in full); T = sum(by[n][i][-1]['t'] for i in full)
            D = sum(by[n][i][-1]['d'] for i in full) / len(full)
            print(f'| {n} | {N / T / 1e6:.2f} M | {D:.1f} | {N / len(full) / 1e6:.1f} M |')
        print('\nTime to reach a depth (median; depths both engines reached in at least 90 % of the positions):\n')
        print('| Depth | ' + ' | '.join(names) + ' | Positions |')
        print('|---|' + '---|' * (len(names) + 1))
        for d in range(4, 40):
            ts = {n: [] for n in names}
            for i in full:
                got = [next((x['t'] for x in by[n][i] if x['d'] >= d), None) for n in names]
                if None not in got:
                    for n, t in zip(names, got):
                        ts[n].append(t)
            if len(ts[names[0]]) >= 0.9 * len(full):
                med = lambda a: sorted(a)[len(a) // 2]
                print(f'| {d} | ' + ' | '.join(f'{med(ts[n]) * 1000:.0f} ms' for n in names) + f' | {len(ts[names[0]])} |')
        if any(r['bm'] or r['am'] for r in rows):
            print('\nSolved (the move shown at that time is a "bm" move / not an "am" move):\n')
            marks = [t for t in (0.1, 0.25, 0.5, 1, 2, 5, 10) if t <= secs + 0.01]
            print('| Engine | ' + ' | '.join(f'{t:g} s' for t in marks) + ' |')
            print('|---|' + '---|' * len(marks))
            for n in names:
                cells = []
                for t in marks:
                    ok = 0
                    for r in rows:
                        if r['engine'] != n or not r['infos']:
                            continue
                        shown = [x for x in r['infos'] if x['t'] <= t]
                        m = shown[-1]['m'] if shown else None
                        ok += bool(m) and ((r['bm'] and m in r['bm']) or (not r['bm'] and r['am'] and m not in r['am']))
                    cells.append(f'{ok} / {len(common)}')
                print(f'| {n} | ' + ' | '.join(cells) + ' |')
        print()

if __name__ == '__main__':
    if sys.argv[1] == 'run':
        run(*sys.argv[2:5], float(sys.argv[5]), sys.argv[6], int(sys.argv[7]) if len(sys.argv) > 7 else 1)
    else:
        report(sys.argv[2:])
