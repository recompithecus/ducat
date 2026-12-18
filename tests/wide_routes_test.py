"""Widescreen route checks of the tile edit model, Widescreen actors' collision and the boss records
(docs/WIDESCREEN.md "Results: invisible blocks").

On ducktales_native (headless build), with the routes' own input and --lag faithful:

  1. picture: full_amazon climbs the vine into row 0 (a row scroll, frames 6060-6120) and breaks the
     stone pile there. With Widescreen at 2688x1216 every frame of the room is wide (no frame falls
     back to the guest frame for "level data differs") and no tile edit lands on an unknown slot;
  2. collision: from full_amazon's frame 6150 (in that room), Widescreen actors on at 2688x1216
     moves Scrooge exactly as the console does through frame 6900 (world X, Y, row, camera, every
     frame): the broken stones are not solid, and the level data stood in for no block he touched;
  3. boss: from full_transylvania's frame 2850, Widescreen actors on spawns the Transylvania boss
     (kind $26) on the same frame as the console, after the boss pan, and the pan runs: Scrooge
     enters the arena.

    py -3 -I tests/wide_routes_test.py --build build/headless
"""

import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from romfile import default_rom  # noqa: E402

ROUTES = ROOT / 'tests' / 'routes'
WIDE = ['--wide-window', '2688x1216']
ACTORS = WIDE + ['--wide-objects', 'on']
LAND, ROW, CAMERA_X, CAMERA_PAGE, BOSS_FIGHT = 0xF6, 0xF1, 0xF2, 0xF3, 0xFB
POS_X, POS_PAGE, POS_Y, STATUS, KIND = 0x720, 0x730, 0x640, 0x700, 0x710
KIND_TRANSYLVANIA_BOSS = 0x26
failures = []


def check(ok, what, detail=''):
    print(('PASS ' if ok else 'FAIL ') + what + (('\n    ' + detail) if detail and not ok else ''))
    if not ok:
        failures.append(what)


class Native:
    def __init__(self, exe, rom, tmp):
        self.exe, self.rom, self.tmp = exe, rom, tmp

    def run(self, route, frames, *args):
        cmd = [str(self.exe), self.rom, '--input', str(ROUTES / f'{route}.txt'), '--frames', str(frames)]
        cmd += ['--lag', 'faithful', *args]
        done = subprocess.run(cmd, capture_output=True, text=True, timeout=1800)
        if done.returncode:
            raise SystemExit(f'{" ".join(cmd)}: exit {done.returncode}\n{done.stderr}')
        return done.stdout

    def frames(self, route, frames, state, *args):
        dump = self.tmp / 'ram.bin'
        dump.unlink(missing_ok=True)
        out = self.run(route, frames, '--load-state', str(state), '--ram-dump', str(dump), *args)
        data = dump.read_bytes()
        return [data[k : k + 0x800] for k in range(0, len(data), 0x800)], out


def scrooge(ram):
    return (ram[ROW], ram[CAMERA_PAGE] << 8 | ram[CAMERA_X], ram[POS_PAGE] << 8 | ram[POS_X], ram[POS_Y])


def boss_frame(frames):
    for i, ram in enumerate(frames):
        if any(ram[STATUS + s] & 0x80 and ram[KIND + s] == KIND_TRANSYLVANIA_BOSS for s in range(1, 16)):
            return i, ram[BOSS_FIGHT] & 0x80 != 0
    return None, False


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--build', required=True)
    ap.add_argument('--config', default='Release')
    ap.add_argument('--rom', default=default_rom())
    args = ap.parse_args()
    build = ROOT / args.build
    exe = next(
        (p for p in (build / args.config / 'ducktales_native.exe', build / 'ducktales_native') if p.exists()), None
    )
    if not exe:
        raise SystemExit(f'no ducktales_native in {build}')
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        nat = Native(exe, args.rom, tmp)

        log = tmp / 'wide.log'
        out = nat.run('full_amazon', 6800, *WIDE, '--wide-log', str(log))
        fallback = [
            int(line.split()[0])
            for line in log.read_text().splitlines()
            if 'level data differs' in line and int(line.split()[0]) >= 6000
        ]
        check(
            not fallback, 'picture: the Amazon room after the vine is wide on every frame', f'4:3 frames {fallback[:8]}'
        )
        unbound = re.search(r'unbound=(\d+)', out)
        check(unbound and unbound.group(1) == '0', 'picture: no tile edit on an unknown slot', out.strip()[-200:])

        amazon = tmp / 'amazon.frame'
        nat.run('full_amazon', 6151, *WIDE, '--save-state', f'6150:{amazon}')
        console, _ = nat.frames('full_amazon', 6900, amazon)
        actors, out = nat.frames('full_amazon', 6900, amazon, *ACTORS)
        moved = [i for i, (a, b) in enumerate(zip(console, actors)) if scrooge(a) != scrooge(b)]
        check(
            len(console) == len(actors) and not moved,
            'collision: Scrooge moves as on the console through the broken stones (actors on)',
            (
                f'first difference at frame {6151 + moved[0]}: {scrooge(console[moved[0]])} vs {scrooge(actors[moved[0]])}'
                if moved
                else ''
            ),
        )

        hall = tmp / 'transylvania.frame'
        nat.run('full_transylvania', 2851, *WIDE, '--save-state', f'2850:{hall}')
        console, _ = nat.frames('full_transylvania', 3500, hall)
        actors, _ = nat.frames('full_transylvania', 3500, hall, *ACTORS)
        want, want_fight = boss_frame(console)
        got, got_fight = boss_frame(actors)
        check(want is not None and want_fight, 'boss: the console spawns the Transylvania boss in its fight')
        check(
            got == want and got_fight,
            'boss: actors on spawns it on the console\'s frame, in the fight',
            f'console frame {want}, actors {got} (fight {got_fight})',
        )
        check(
            any(ram[LAND] == 5 for ram in actors), 'boss: the boss pan runs with actors on (Scrooge enters the arena)'
        )
    print(f'wide_routes_test: {len(failures)} failures' if failures else 'wide_routes_test: ok')
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main())
