"""Measure the game's actors against the Hor+ picture (docs/WIDESCREEN.md, "Actors").

    ducktales_native ROM --input ROUTE --frames N --ram-dump ram.bin \\
        --wide-window 1920x1080 --wide-window 2688x1216 --wide-log wide.log
    py -3 -I tools/wide_actors.py ram.bin wide.log [--rom ROM] [--shape 2688x1216] [--events FILE]

Read-only: it reads the RAM after every frame (--ram-dump) and the picture's
log (--wide-log), and changes nothing. For one window shape it reports:

  lag        whether the guest's view in frame f (the scroll it was drawn with)
             is the camera $F3:$F2 at the end of frame f - 1, the RAM the
             frame's sprites were built from (bank 5 $8000 runs before the
             spawner, and the OAM it builds is shown one frame later)
  slots      live object slots 1-15 ($0700 bit 7) per frame, and record spawns
             that found no free slot ($F7BE): the spawner's index moved over
             a record that is neither consumed ($0120 bit) nor held by a live
             slot ($07F0) at the end of the frame, and is not left of the
             camera
  lifecycle  where each spawn and each despawn happened, as the signed world
             distance from the guest's column 0 of the frame that shows it:
             in the guest's columns, in a visible margin, or outside the
             picture. A despawn off the guest is the builder's cull ($80BE):
             an object on another page whose low byte distance is $40 or more
  margins    live world objects (not hidden) whose anchor lies in a visible
             margin of a wide frame: the actors the margins could draw from
             the game's own state
  absent     the row's land records (bank 6 tables at $60-$69) that are not
             consumed, not hidden by their template and not held by a slot,
             whose X lies in a visible margin: the actors an activation at the
             picture's edges would have to bring
  wrap       live world objects kept outside the keep band [-$40, $140) of
             the camera only by the 6502's 8-bit distance (dx mod 256)
  estimate   live slots plus absent records in the visible picture: a lower
             bound of the slots a spawn window as wide as the picture needs

--events writes one line per spawn and despawn. Status words as in
docs/MEMORY-MAP.md; the record fields are a hypothesis there.
"""

import argparse
import re
import sys
from collections import Counter
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from romfile import default_rom  # noqa: E402

RAM = 0x800
SLOTS = 16
STATUS, FLAGS, ACTION, KIND, WX, WPAGE, RECORD = 0x0700, 0x0600, 0x0620, 0x0710, 0x0720, 0x0730, 0x07F0
CAMERA_X, CAMERA_PAGE, LAND, ROW = 0xF2, 0xF3, 0xF6, 0xF1
SPAWN_RIGHT, SPAWN_LEFT, SPAWN_FIRST, MOVE_SIDE = 0x4C, 0x4D, 0x4E, 0x4B
SPAWN_TABLES, CONSUMED = 0x60, 0x0120
TEMPLATES = 0xBE16
SCRIPT_LO, SCRIPT_HI, META_LO, META_HI = 0xB1C7, 0xB257, 0x9681, 0x9779
LIVE, WORLD, HIDDEN = 0x80, 0x20, 0x10
KEEP = 0x40
NEVER_CULLED = 0x5A
SKIPPED = 0xFF
LINE = re.compile(
    r'^(\d+) (\d+)x(\d+) wide=(\d)(?: why="[^"]*")? view=(-?\d+) world=(-?\d+) guest=(-?\d+) room=(\d+):(\d+)-(\d+)'
)


def plan_width(w, h):
    k = max(1, min(w // 256, h // 240))
    budget = w // k - 256
    left = min(budget // 2, 512)
    right = min(budget - budget // 2, 512)
    return 256 + left + right


class Rom:
    def __init__(self, path):
        data = Path(path).read_bytes()
        self.prg = data[16 : 16 + 8 * 0x4000]

    def bank(self, n, addr):
        return self.prg[(n if addr < 0xC000 else 7) * 0x4000 + (addr & 0x3FFF)]

    def bank6(self, addr):
        return self.bank(6, addr)

    def pieces(self, action, frame=0):
        """Sprites of the metasprite an action's script shows at a frame (bank 5 $8000)."""
        rd = lambda a: self.bank(5, a & 0xFFFF)  # noqa: E731
        script = rd(SCRIPT_LO + action) | rd(SCRIPT_HI + action) << 8
        meta_id = rd(script + 2 + (frame & 0x7F))
        meta = rd(META_LO + meta_id) | rd(META_HI + meta_id) << 8
        return rd(meta) + 1


def frames(path):
    with open(path, 'rb') as f:
        while True:
            ram = f.read(RAM)
            if len(ram) < RAM:
                return
            yield ram


def wide_lines(path, shape):
    out = {}
    for line in open(path):
        m = LINE.match(line)
        if m and '%sx%s' % (m[2], m[3]) == shape:
            out[int(m[1])] = {
                'wide': m[4] == '1',
                'view': int(m[5]),
                'world': int(m[6]),
                'room': (int(m[9]) * 256, (int(m[10]) + 1) * 256),
            }
    return out


def camera(ram):
    return ram[CAMERA_PAGE] << 8 | ram[CAMERA_X]


def world_x(ram, n):
    return ram[WPAGE + n] << 8 | ram[WX + n]


def live_world(ram, n):
    s = ram[STATUS + n]
    return s & LIVE and s & WORLD


def table(ram, rom, i, y):
    p = (ram[SPAWN_TABLES + 2 * i] | ram[SPAWN_TABLES + 2 * i + 1] << 8) + y
    return ram[p] if p < RAM else rom.bank6(p & 0xFFFF)


def row_records(ram, rom):
    """(index, world X, hidden by template, kind) of the current row's records."""
    out = []
    y = table(ram, rom, 2, ram[ROW])
    while y < 256:
        page = table(ram, rom, 0, y)
        if page & 0x80:
            break
        kind_type = table(ram, rom, 4, y)
        at = ((TEMPLATES >> 8) + (kind_type >> 6 & 1)) << 8 | (TEMPLATES & 0xFF)
        at = (at + (kind_type << 2 & 0xFF)) & 0xFFFF
        status = rom.bank6(at) & 0xF0
        sprites = rom.pieces(rom.bank6(at + 1))
        out.append((y, page << 8 | table(ram, rom, 1, y), bool(status & HIDDEN), rom.bank6(at + 2), sprites))
        y += 1
    return out


def consumed(ram, y):
    return ram[CONSUMED + (y >> 3)] >> (y & 7) & 1


def place(dx, w, view):
    if 0 <= dx < 256:
        return 'guest'
    lo, hi = w['visible']
    return 'margin' if lo <= view + dx < hi else 'outside'


def visible(w, width):
    return max(w['world'], w['room'][0]), min(w['world'] + width, w['room'][1])


def report(args):
    rom = Rom(args.rom)
    w, h = (int(v) for v in args.shape.split('x'))
    width = plan_width(w, h)
    log = wide_lines(args.wide_log, args.shape)
    events = open(args.events, 'w') if args.events else None
    c = Counter()
    live_hist, spawn_at, despawn_at, est_hist, drawn_hist = Counter(), Counter(), Counter(), Counter(), Counter()
    cull_dx, wrap_examples, absent_records, fail_examples = Counter(), [], set(), []
    prev = None
    for f, ram in enumerate(frames(args.ram)):
        wl = log.get(f)
        if wl:
            wl['visible'] = visible(wl, width)
        live = [n for n in range(1, SLOTS) if ram[STATUS + n] & LIVE]
        live_hist[len(live)] += 1
        if prev is not None and wl and wl['wide']:
            c['wide'] += 1
            c['lag_prev'] += wl['view'] == camera(prev)
            c['lag_same'] += wl['view'] == camera(ram)
            drawn = 0
            for n in range(1, SLOTS):
                if not live_world(prev, n) or prev[STATUS + n] & HIDDEN or prev[FLAGS + n] == SKIPPED:
                    continue
                if place(world_x(prev, n) - wl['view'], wl, wl['view']) == 'margin':
                    drawn += 1
            drawn_hist[drawn] += 1
            c['margin_actor_frames'] += drawn > 0
            held = {prev[RECORD + n] for n in range(1, SLOTS) if prev[STATUS + n] & LIVE}
            absent = 0
            for y, x, hidden, kind, sprites in row_records(prev, rom):
                if hidden or consumed(prev, y) or y in held or prev[LAND] >= 5:
                    continue
                if place(x - wl['view'], wl, wl['view']) == 'margin':
                    absent += 1
                    absent_records.add((prev[LAND], prev[ROW], y, x, kind, sprites))
            c['absent_frames'] += absent > 0
            est = len([n for n in range(1, SLOTS) if prev[STATUS + n] & LIVE]) + absent
            est_hist[est] += 1
        if prev is not None:
            lifecycle(prev, ram, f, log, c, spawn_at, despawn_at, cull_dx, events)
            spawn_failures(prev, ram, rom, f, c, fail_examples)
            for n in range(1, SLOTS) if ram[LAND] < 5 and wl and wl['wide'] else ():
                if live_world(ram, n) and ram[FLAGS + n] != SKIPPED and ram[ACTION + n] != NEVER_CULLED:
                    dx = world_x(ram, n) - camera(ram)
                    if not -KEEP <= dx < 256 + KEEP:
                        c['wrap_kept'] += 1
                        if len(wrap_examples) < 8:
                            wrap_examples.append((f, n, dx))
        prev = ram
    print_report(args, width, c, live_hist, spawn_at, despawn_at, cull_dx, drawn_hist, absent_records, est_hist)
    print('wrap examples (frame, slot, dx):', wrap_examples)
    print('spawn failure examples (frame, record, x, camera):', fail_examples[:8])


def lifecycle(prev, ram, f, log, c, spawn_at, despawn_at, cull_dx, events):
    for n in range(1, SLOTS):
        was, now = prev[STATUS + n] & LIVE, ram[STATUS + n] & LIVE
        same = was and now and prev[RECORD + n] == ram[RECORD + n]
        if was and not same and prev[STATUS + n] & WORLD:
            shown = log.get(f)
            dx = world_x(prev, n) - camera(prev)
            where = place(dx, shown, camera(prev)) if shown and shown['wide'] else 'narrow'
            despawn_at[where] += 1
            if not 0 <= dx < 256 and where == 'margin':
                cull_dx[(prev[KIND + n], dx)] += 1
            if events:
                events.write(
                    '%d despawn slot=%d record=%d kind=%02X dx=%d %s\n'
                    % (f, n, prev[RECORD + n], prev[KIND + n], dx, where)
                )
        if now and not same and ram[STATUS + n] & WORLD:
            shown = log.get(f + 1)
            dx = world_x(ram, n) - camera(ram)
            where = place(dx, shown, camera(ram)) if shown and shown['wide'] else 'narrow'
            spawn_at[(where, 'record' if ram[RECORD + n] != 0xFF else 'other')] += 1
            if events:
                events.write(
                    '%d spawn slot=%d record=%d kind=%02X dx=%d %s\n'
                    % (f, n, ram[RECORD + n], ram[KIND + n], dx, where)
                )


def spawn_failures(prev, ram, rom, f, c, examples):
    if (prev[LAND], prev[ROW], prev[SPAWN_FIRST]) != (ram[LAND], ram[ROW], ram[SPAWN_FIRST]) or ram[LAND] >= 5:
        return
    if ram[MOVE_SIDE] & 1:
        tried = range(prev[SPAWN_RIGHT], ram[SPAWN_RIGHT]) if ram[SPAWN_RIGHT] >= prev[SPAWN_RIGHT] else ()
    else:
        tried = range(ram[SPAWN_LEFT], prev[SPAWN_LEFT]) if ram[SPAWN_LEFT] <= prev[SPAWN_LEFT] else ()
    held = {ram[RECORD + n] for n in range(1, SLOTS) if ram[STATUS + n] & LIVE}
    for y in tried:
        c['attempts'] += 1
        x = table(ram, rom, 0, y) << 8 | table(ram, rom, 1, y)
        if consumed(ram, y) or y in held or x < camera(ram):
            continue
        c['failures'] += 1
        examples.append((f, y, x, camera(ram)))


def print_report(args, width, c, live_hist, spawn_at, despawn_at, cull_dx, drawn_hist, absent_records, est_hist):
    print('shape %s: picture %d columns, %d wide frames' % (args.shape, width, c['wide']))
    print('lag: view = camera at the end of f-1 on %d, at the end of f on %d' % (c['lag_prev'], c['lag_same']))
    print('live slots 1-15 per frame: max %d; histogram %s' % (max(live_hist), dict(sorted(live_hist.items()))))
    print('record spawns tried %d, without a free slot %d' % (c['attempts'], c['failures']))
    print('spawns by place: %s' % dict(sorted(spawn_at.items())))
    print('despawns by place: %s' % dict(sorted(despawn_at.items())))
    print('margin despawns by (kind, dx): %s' % dict(sorted(cull_dx.items())))
    print(
        'wide frames with a live actor in a margin: %d; per frame %s'
        % (c['margin_actor_frames'], dict(sorted(drawn_hist.items())))
    )
    print(
        'wide frames with an absent record in a margin: %d; distinct records %d'
        % (c['absent_frames'], len(absent_records))
    )
    for land, row, y, x, kind, sprites in sorted(absent_records):
        print('  absent land=%d row=%d record=%d x=%d kind=%02X sprites=%d' % (land, row, y, x, kind, sprites))
    print(
        'slots estimate (live + absent in picture): max %d; frames over 15: %d'
        % (max(est_hist or {0: 0}), sum(v for k, v in est_hist.items() if k > 15))
    )
    print('live world objects kept only by the 8-bit distance: %d slot-frames' % c['wrap_kept'])


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('ram', help='--ram-dump of ducktales_native')
    ap.add_argument('wide_log', help='--wide-log of the same run')
    ap.add_argument('--rom', default=default_rom())
    ap.add_argument('--shape', default='2688x1216')
    ap.add_argument('--events')
    report(ap.parse_args())


if __name__ == '__main__':
    main()
