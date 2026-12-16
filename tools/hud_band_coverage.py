#!/usr/bin/env python3
"""Summarise ducktales_native --wide-band-log files (docs/WIDESCREEN.md "HUD band coverage").

Each log line is one frame at one window size (src/native/native_wide_band.h). This tool groups
the frames by land ($F6) and by kind, and prints, per window size:

  frames     gameplay frames (a land, the HUD split on) by kind: wide, boss fight, row scroll,
             blanked, other non-wide; and the frames outside gameplay
  split      the playfield's first line (the HUD band is lines 0 to it - 1)
  band       HUD band pixels if the HUD were removed: level data of the same map row, of an
             adjacent map row, or none (above the top of the map, a sealed or empty map cell,
             outside the picture's bounds, no verified level data), for the guest's columns and
             the margins
  margins    margin columns of the current picture: level data or black, the black split by
             cause (one-screen room, narrow room, wall clamp, a frame that is not wide)
  extra rows the window's rows above and below the 240-line picture (1920x1080: 15 + 15) and
             the picture columns whose map row above or below holds a screen
  checks     the decode against the guest (vseam) and against the game's own nametable 1 (nt1)

    py -3 -I tools/hud_band_coverage.py LOG [LOG ...] [--worst N] [--from LOG=FRAME]

Output derives from the user's ROM and is not committed.
"""

import argparse
import gzip
import re
from collections import Counter, defaultdict

LANDS = ['The Amazon', 'Transylvania', 'African Mines', 'The Himalayas', 'The Moon']
CLASSES = ['same row', 'adjacent row', 'above map top', 'sealed/empty cell', 'outside bounds', 'no level data']
FIELD = re.compile(r'(\w+)=("[^"]*"|\S+)')


def parse(line):
    head = line.split(None, 2)
    d = dict((k, v.strip('"')) for k, v in FIELD.findall(head[2]))
    d['frame'], d['shape'] = int(head[0]), head[1]
    for k in ('land', 'row', 'cam', 'top', 'ea', 'e8', 'pw', 'gx', 'view', 'roomw', 'bw', 'mD', 'mB'):
        d[k] = int(d[k])
    d['g'] = [int(x) for x in d['g'].split(',')]
    d['m'] = [int(x) for x in d['m'].split(',')]
    d['ok'] = d['ok'] == '1'
    d['wide'] = d['wide'] == '1'
    return d


def kind(d):
    if d['land'] == 5 and d['ea'] and 40 <= d['top'] <= 56:
        return 'boss pan ($F6 = 5)'
    if d['land'] >= 5 or d['why'] == 'not a land':
        return 'outside: not a land'
    if not d['ea']:
        return 'outside: no HUD split'
    if d['wide']:
        return 'wide'
    if not 40 <= d['top'] <= 56:
        return 'no HUD band (split at %s)' % ('none' if d['top'] < 0 else 'line %d' % d['top'])
    if d['why'] == 'row scroll':
        return 'row scroll'
    if d['why'] == 'boss fight':
        return 'boss fight'
    if d['why'] == 'blanked':
        return 'blanked'
    if d['why'].startswith('playfield scrolled'):
        return 'first frame after a row scroll or respawn'
    return 'other: ' + d['why']


def margin_causes(d):
    """Black margin columns of the current picture by cause."""
    black = d['mB']
    if not d['wide']:
        k = kind(d)
        return {'not wide: ' + ('no HUD band' if k.startswith('no HUD band') else k): black} if black else {}
    out = {}
    pw, room = d['pw'], d['roomw']
    narrow = max(0, pw - room) if room < pw else 0
    if narrow:
        out['one-screen room' if room == 256 else 'narrow room'] = narrow
    if black - narrow:
        out['wall clamp'] = black - narrow
    return out


class Stats:
    def __init__(self):
        self.frames = Counter()
        self.tops = Counter()
        self.band_g = defaultdict(lambda: [0] * 6)
        self.band_m = defaultdict(lambda: [0] * 6)
        self.margin_data = Counter()
        self.margin_cols = Counter()
        self.black = Counter()
        self.slid = Counter()
        self.slid_black = Counter()
        self.unverified = Counter()
        self.vseam = Counter()
        self.nt1 = [0, 0]
        self.fill = [0, 0]
        self.updown = Counter()
        self.worst = []

    def add(self, d):
        k = kind(d)
        self.frames[k] += 1
        if k.startswith('outside'):
            return
        self.tops[d['top']] += 1
        for i in range(6):
            self.band_g[k][i] += d['g'][i]
            self.band_m[k][i] += d['m'][i]
        self.margin_cols[k] += d['pw'] - 256
        self.margin_data[k] += d['mD']
        for cause, n in margin_causes(d).items():
            self.black[cause] += n
        budget = (d['pw'] - 256) // 2
        if d['wide'] and d['gx'] != budget:
            self.slid[k] += 1
            self.slid_black[k] += d['mB']
        if d['map'] != 'none':
            self.vseam[k + (' verified' if d['ok'] else ' not verified')] += 1
        if not d['ok']:
            self.unverified[k] += 1
        a, b = map(int, d['nt1'].split('/'))
        self.nt1[0] += a
        self.nt1[1] += b
        a, b = map(int, d['fill'].split('/'))
        self.fill[0] += a
        self.fill[1] += b
        if 'vx' in d and d['ok']:
            self.updown['frames'] += 1
            self.updown['columns'] += d['pw']
            self.updown['up'] += int(d['up'])
            self.updown['down'] += int(d['down'])
        if d['wide']:
            self.worst.append((d['mB'], d['frame'], d['land'], d['row'], d['view'], d['roomw'], d['bw']))


def pct(a, b):
    return '%.1f%%' % (100.0 * a / b) if b else '-'


def report(title, st, worst_n):
    print(f'### {title}\n')
    total = sum(v for k, v in st.frames.items() if not k.startswith('outside'))
    print(
        f'Gameplay frames: {total}; outside gameplay: '
        + ', '.join(f'{k[9:]} {v}' for k, v in sorted(st.frames.items()) if k.startswith('outside'))
        + '\n'
    )
    print(
        '| Kind | Frames | HUD band, guest columns: same row / adjacent row / none | '
        'HUD band, margins: same row / adjacent row / none (why) | Margin columns: data / black |'
    )
    print('|---|---|---|---|---|')
    for k in sorted(st.frames):
        if k.startswith('outside'):
            continue
        g, m = st.band_g[k], st.band_m[k]
        gt, mt = sum(g), sum(m)
        why_g = ', '.join(f'{CLASSES[i]} {pct(g[i], gt)}' for i in range(2, 6) if g[i])
        why_m = ', '.join(f'{CLASSES[i]} {pct(m[i], mt)}' for i in range(2, 6) if m[i])
        cols = st.margin_cols[k]
        print(
            f'| {k} | {st.frames[k]} | {pct(g[0], gt)} / {pct(g[1], gt)} / {pct(sum(g[2:]), gt)}'
            f'{" (" + why_g + ")" if why_g else ""} | {pct(m[0], mt)} / {pct(m[1], mt)} / {pct(sum(m[2:]), mt)}'
            f'{" (" + why_m + ")" if why_m else ""} | {pct(st.margin_data[k], cols)} / '
            f'{pct(cols - st.margin_data[k], cols)} |'
        )
    allcols = sum(st.margin_cols.values())
    print(
        '\nBlack margin columns by cause (share of all gameplay margin columns, '
        f'{allcols} = frames x columns): '
        + ', '.join(f'{c} {v} ({pct(v, allcols)})' for c, v in st.black.most_common())
    )
    print('Split (first playfield line): ' + ', '.join(f'{t}: {n}' for t, n in sorted(st.tops.items())))
    print(
        'Wide frames slid against a room edge: '
        + ', '.join(f'{k} {v} ({st.slid_black[k]} black columns)' for k, v in st.slid.items())
    )
    print(
        'Decode checked against the guest (vseam under 2 %): '
        + ', '.join(f'{k} {v}' for k, v in sorted(st.vseam.items()))
    )
    print(f'Game nametable 1 tile rows 0-5 equal to the decode: {st.nt1[0]} / {st.nt1[1]} tiles')
    print(f'Decoded band in the guest columns, non-backdrop pixels: {pct(st.fill[0], st.fill[1])}')
    if st.updown['frames']:
        u = st.updown
        print(
            f"Extra window rows: columns with a screen in the map row above {pct(u['up'], u['columns'])}, "
            f"below {pct(u['down'], u['columns'])} ({u['frames']} verified gameplay frames)"
        )
    if worst_n:
        print('\nWorst wide frames (black margin columns, frame, land, row, view, room width, bounds width):')
        seen = set()
        for w in sorted(st.worst, key=lambda t: (-t[0], t[1])):
            key = (w[0], w[2], w[3], w[5], w[6])
            if key in seen or not w[0]:
                continue
            seen.add(key)
            print(f'  {w[0]} black, frame {w[1]}, {LANDS[w[2]]} row {w[3]}, view {w[4]}, room {w[5]}, bounds {w[6]}')
            if len(seen) >= worst_n:
                break
    print()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('logs', nargs='+')
    ap.add_argument('--worst', type=int, default=8)
    ap.add_argument(
        '--from',
        dest='start',
        action='append',
        default=[],
        metavar='LOG=FRAME',
        help='skip the frames of LOG before FRAME (a route whose start repeats another route)',
    )
    a = ap.parse_args()
    by = defaultdict(Stats)
    start = dict((k, int(v)) for k, v in (s.rsplit('=', 1) for s in a.start))
    for path in a.logs:
        first = next((v for k, v in start.items() if path.endswith(k)), 0)
        opener = gzip.open if path.endswith('.gz') else open
        with opener(path, 'rt') as f:
            for line in f:
                d = parse(line)
                if d['frame'] < first:
                    continue
                land = LANDS[d['land']] if d['land'] < 5 else None
                by[(d['shape'], 'all')].add(d)
                if land:
                    by[(d['shape'], land)].add(d)
    for shape in sorted({s for s, _ in by}):
        print(f'## {shape}\n')
        for land in ['all'] + LANDS:
            if (shape, land) in by:
                report(f'{shape}, {land}', by[(shape, land)], a.worst)


if __name__ == '__main__':
    main()
