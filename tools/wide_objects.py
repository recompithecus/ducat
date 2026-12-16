"""Measure Widescreen actors as the game's own objects (docs/WIDESCREEN.md, "Actors at the picture's edge").

    ducktales_native ROM --input ROUTE --frames N --ram-dump ram.bin --wide-window 2688x1216 \\
        --wide-objects on|off --wide-objects-log objects.log
    python3 tools/wide_objects.py ram.bin objects.log [--rom ROM] [--window picture|guest] [--events FILE]

Read-only. The log (native_wide_objects.c) gives per frame the picture's world columns L-R that show
the RAM after the frame (the last picture's margins at the camera after it, cut at its room bounds)
and the world extent of every live slot's sprites; the RAM dump gives the records, the consumed bits
and Scrooge. With --window guest the window is the camera's 256 columns (the option off: the
console's spawn window).

  place     each spawn (the first frame a slot holds an object) and despawn (the last), by the
            extent of its sprites against the picture: outside, edge (crossing or touching L or R), inside,
            narrow (no wide picture), unseen (no sprite drawn: hidden, blinked, no metasprite)
  pops      a record spawn or a despawn with its whole extent inside the picture, except a
            despawn the game made on purpose: the record consumed, the slot beaten (kind $0B) or
            after its kind changed (kind 0), Scrooge within 48 pixels (a contact), an object that
            fell out of the bottom, one that blinked before it went (a dropped item running out), or one parked for a slot (the window draws it where it waits). A
            parked object's return ('unpark') is not a spawn pop either Spawns in the first 2 frames of a land or
            row, after a frame without a wide picture, after a camera jump (a respawn, a warp) or after a
            frame with no live record object (the game cleared them: a respawn) are
            'start' and not pops, as are despawns in such a frame or in a frame that leaves no live
            record object (the game clears the slots)
  owners    frames with one record in two live slots, or in a slot and the park list
  lost      a visit of a record (frames its X stays inside the window, in a land with a wide picture of its row, no
            boss fight)
            in which no slot held it and it was not consumed: a spawn the window should have made.
            A hidden block or dropper (spawned in the guest's columns) is due only once its X was
            in the guest's columns during the visit. A visit still open at the end of the log counts
            only after 60 frames
  slots     live slots 1-15 per frame, by land; the spawner's waits for a free slot (full=)
"""

import argparse
import sys
from collections import Counter, defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from romfile import default_rom  # noqa: E402
from wide_actors import RAM, Rom, consumed, frames, row_records  # noqa: E402

LAND, ROW, BOSS = 0xF6, 0xF1, 0xFB
STATUS, KIND, RECORD, WX, WPAGE = 0x0700, 0x0710, 0x07F0, 0x0720, 0x0730
LIVE, WORLD = 0x80, 0x20
DEFEATED = 0x0B
Y = 0x0640
FLAGS, BLINK = 0x0600, 0x02  # a blinking object is running out (a dropped item's timer)
FELL_Y = 0xC8  # an object this low left the screen at the bottom (Obj_Fall despawns it)
NATIVE_KINDS = (0x08, 0x0A)  # hidden records of these spawn in the guest's columns (decomp/wide.h)
NEAR = 48
START = 2
OPEN_VISIT = 60  # a visit still open when the log ends counts as lost only after this many frames
JUMP = 8  # pixels the camera moves in one frame at most while scrolling; more is a respawn or a warp


def parse_log(path):
    out = {}
    for line in open(path):
        parts = line.split()
        f = int(parts[0])
        kv = {}
        slots = {}
        for p in parts[1:]:
            if '=' in p:
                k, v = p.split('=', 1)
                kv[k] = v
            elif p.count(':') >= 7:
                s, kind, rec, wx, st, fl, x0, x1 = p.split(':')[:8]
                ext = None if x0 == '-' else (int(x0), int(x1))
                slots[int(s)] = (int(kind, 16), int(rec), int(wx), ext)
        first = kv.get('slots', '')
        if first.count(':') >= 7:
            s, kind, rec, wx, st, fl, x0, x1 = first.split(':')[:8]
            slots[int(s)] = (int(kind, 16), int(rec), int(wx), None if x0 == '-' else (int(x0), int(x1)))
        pic = None if kv.get('pic', '-') == '-' else tuple(int(v) for v in kv['pic'].split('-'))
        parked = set() if kv.get('parked', '-') == '-' else {int(v) for v in kv['parked'].split(',')}
        out[f] = {
            'cam': int(kv['cam']),
            'pic': pic,
            'active': kv.get('active') == '1',
            'slots': slots,
            'parked': parked,
            'full': int(kv.get('full', 0)),
            'land': int(kv['land']),
            'row': int(kv['row']),
            'boss': kv.get('boss') == '1',
        }
    return out


def place(ext, pic):
    if pic is None:
        return 'narrow'
    if ext is None:
        return 'unseen'
    x0, x1 = ext
    left, right = pic
    if x1 <= left or x0 > right:
        return 'outside'
    if x0 <= left or x1 >= right + 1:
        return 'edge'
    return 'inside'


def window_of(entry, mode):
    if mode == 'guest':
        return (entry['cam'], entry['cam'] + 255)
    return entry['pic']


def world_x(ram, n):
    return ram[WPAGE + n] << 8 | ram[WX + n]


def report(args):
    log = parse_log(args.log)
    rom = Rom(args.rom)
    events = open(args.events, 'w') if args.events else None
    spawns, despawns = defaultdict(Counter), defaultdict(Counter)
    pops = []
    live_by_land = defaultdict(Counter)
    dup_frames = 0
    dups = []
    misaligned = 0
    visits = {}
    lost = []
    prev = prev_entry = None
    since_start = 0
    last_full = 0
    full_by_land = Counter()
    for f, ram in enumerate(frames(args.ram)):
        entry = log.get(f)
        if entry is None:
            prev = None
            continue
        if entry['cam'] != (ram[0xF3] << 8 | ram[0xF2]):
            misaligned += 1
        in_land = ram[LAND] < 5
        win = window_of(entry, args.window)
        jump = prev_entry is not None and abs(entry['cam'] - prev_entry['cam']) > JUMP
        cleared = prev is not None and not any(
            prev[STATUS + n] & LIVE and prev[RECORD + n] != 0xFF for n in range(1, 16)
        )
        cleared_now = not any(ram[STATUS + n] & LIVE and ram[RECORD + n] != 0xFF for n in range(1, 16))
        if (
            prev is None
            or prev[LAND] != ram[LAND]
            or prev[ROW] != ram[ROW]
            or prev_entry['pic'] is None
            or jump
            or cleared
        ):
            since_start = 0
        else:
            since_start += 1
        if entry['full'] > last_full:
            full_by_land[ram[LAND]] += entry['full'] - last_full
        last_full = entry['full']
        live = [n for n in range(1, 16) if ram[STATUS + n] & LIVE]
        if in_land:
            live_by_land[ram[LAND]][len(live)] += 1
        recs = [ram[RECORD + n] for n in live if ram[RECORD + n] != 0xFF]
        if in_land and (len(recs) != len(set(recs)) or set(recs) & entry['parked']):
            dup_frames += 1
            if len(dups) < 10:
                dups.append((f, sorted((ram[RECORD + n], n, ram[KIND + n]) for n in live if ram[RECORD + n] != 0xFF)))
        if prev is not None and in_land:
            for n in range(1, 16):
                was, now = prev[STATUS + n] & LIVE, ram[STATUS + n] & LIVE
                same = was and now and prev[RECORD + n] == ram[RECORD + n]
                if was and not same and prev[STATUS + n] & WORLD:
                    kind = prev[KIND + n]
                    ext = prev_entry['slots'].get(n, (0, 0, 0, None))[3]
                    where = place(ext, window_of(prev_entry, args.window))
                    rec = prev[RECORD + n]
                    near = abs(world_x(prev, n) - world_x(prev, 0)) < NEAR
                    cause = (
                        'consumed'
                        if rec != 0xFF and consumed(ram, rec)
                        else (
                            'beaten'
                            if kind == DEFEATED
                            else (
                                'near'
                                if near
                                else (
                                    'expired'
                                    if prev[FLAGS + n] & BLINK
                                    else (
                                        'fell'
                                        if prev[Y + n] >= FELL_Y
                                        else 'parked' if rec in entry['parked'] else 'effect' if kind == 0 else 'other'
                                    )
                                )
                            )
                        )
                    )
                    despawns[kind][where] += 1
                    if where == 'inside' and cause == 'other' and since_start > 0 and not cleared_now:
                        pops.append(
                            (
                                f,
                                'despawn/' + cause,
                                n,
                                kind,
                                rec,
                                world_x(prev, n),
                                ext,
                                window_of(prev_entry, args.window),
                            )
                        )
                    if events:
                        events.write(
                            '%d despawn slot=%d kind=%02X record=%d x=%d ext=%s win=%s %s %s\n'
                            % (f, n, kind, rec, world_x(prev, n), ext, window_of(prev_entry, args.window), where, cause)
                        )
                if now and not same and ram[STATUS + n] & WORLD:
                    kind = ram[KIND + n]
                    ext = entry['slots'].get(n, (0, 0, 0, None))[3]
                    where = place(ext, win)
                    rec = ram[RECORD + n]
                    origin = 'unpark' if rec in prev_entry['parked'] else 'record' if rec != 0xFF else 'other'
                    spawns[kind][(where, origin)] += 1
                    if where == 'inside' and origin == 'record' and since_start >= START:
                        pops.append((f, 'spawn', n, kind, rec, world_x(ram, n), ext, win))
                    if events:
                        events.write(
                            '%d spawn slot=%d kind=%02X record=%d x=%d ext=%s win=%s %s %s\n'
                            % (f, n, kind, rec, world_x(ram, n), ext, win, where, origin)
                        )
        # lost: visits of records inside the window
        held = {ram[RECORD + n] for n in live} | entry['parked']
        current = set()
        if (
            in_land
            and win is not None
            and not (ram[BOSS] & 0x80)
            and entry['pic'] is not None
            and (args.window == 'guest' or entry['active'])
        ):
            for y, x, hidden, kind, sprites in row_records(ram, rom):
                if win[0] <= x <= win[1]:
                    key = (ram[LAND], ram[ROW], y)
                    current.add(key)
                    v = visits.setdefault(
                        key,
                        {
                            'first': f,
                            'held': False,
                            'consumed': False,
                            'kind': kind,
                            'x': x,
                            'frames': 0,
                            'due': not (hidden and kind in NATIVE_KINDS),
                        },
                    )
                    v['frames'] += 1
                    v['due'] |= entry['cam'] <= x <= entry['cam'] + 255
                    v['held'] |= y in held
                    v['consumed'] |= bool(consumed(ram, y))
        for key in [k for k in visits if k not in current]:
            v = visits.pop(key)
            if not v['held'] and not v['consumed'] and v['due'] and v['frames'] > 2:
                lost.append((v['first'], f) + key + (v['kind'], v['x']))
        prev, prev_entry = ram, entry
    for key, v in visits.items():
        if not v['held'] and not v['consumed'] and v['due'] and v['frames'] > OPEN_VISIT:
            lost.append((v['first'], None) + key + (v['kind'], v['x']))
    print('window: %s; log frames whose camera is not the RAM dump\'s: %d' % (args.window, misaligned))
    print('per kind: spawns (place/origin) | despawns (place)')
    for kind in sorted(set(spawns) | set(despawns)):
        sp = ' '.join('%s/%s=%d' % (w, o, c) for (w, o), c in sorted(spawns[kind].items()))
        de = ' '.join('%s=%d' % (w, c) for w, c in sorted(despawns[kind].items()))
        print('  kind %02X: %s | %s' % (kind, sp or '-', de or '-'))
    print('pops inside the window: %d' % len(pops))
    for p in pops:
        print('  frame %d %s slot=%d kind=%02X record=%d x=%d ext=%s win=%s' % p)
    print('frames with a record in two live slots: %d' % dup_frames)
    for f, rs in dups:
        print('  frame %d (record, slot, kind): %s' % (f, rs))
    print('lost visits (no slot held the record while it was in the window): %d' % len(lost))
    for item in lost:
        print('  frames %s-%s land=%d row=%d record=%d kind=%02X x=%d' % item)
    for land in sorted(live_by_land):
        h = live_by_land[land]
        print(
            'land %d: live slots max %d, frames at 15 %d; spawner waits for a slot %d'
            % (land, max(h), h.get(15, 0), full_by_land.get(land, 0))
        )


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('ram', help='--ram-dump of ducktales_native')
    ap.add_argument('log', help='--wide-objects-log of the same run')
    ap.add_argument('--rom', default=default_rom())
    ap.add_argument('--window', choices=('picture', 'guest'), default='picture')
    ap.add_argument('--events')
    report(ap.parse_args())


if __name__ == '__main__':
    main()
