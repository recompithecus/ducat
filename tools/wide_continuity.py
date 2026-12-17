#!/usr/bin/env python3
"""Measure the gameplay frames whose Hor+ picture is not wide (docs/WIDESCREEN.md "Continuity").

Reads one run of ducktales_native with a --wide-window, its --wide-log and its --ram-dump (2 KiB of CPU RAM
after every frame), and lists every stretch of gameplay frames that the first window size does not show
wide, with its cause and frame range. Read-only; standard library only.

usage: py -3 -I tools/wide_continuity.py WIDE_LOG RAM_DUMP [--size WxH] [--flat-from LOG] [--all] [--json OUT]

Gameplay is a frame of a land ($F6 < 5) with the HUD split on ($EA) or blanked between two such frames
(a transition inside the land), and a frame of the boss pan ($F6 = 5 with the HUD split on). The cause
of a frame that is not wide comes from the RAM after it, first match: blanked ($E8: the screen is black,
listed but not counted as visible), paused ($E6), row scroll ($E9), boss pan, boss fight ($FB bit 7),
scripted camera ($78 bit 1), background off below the split ($F8), no HUD split ($EA = 0), then the
picture's own reason (the log's why=). A frame whose guest picture is one colour (the log's flat=1, written
with continuity on, or taken from --flat-from LOG of a run of the same frames) is listed as "flat (one colour)":
its picture is the same wide or not. --all lists the wide stretches too.
"""

import json
import sys

LAND, HUD_SPLIT, PPU_OFF, ROW_SCROLL, BG_OFF = 0xF6, 0xEA, 0xE8, 0xE9, 0xF8
BOSS, SCENE, PAUSE, ROW, CAMERA_X, CAMERA_PAGE = 0xFB, 0x78, 0xE6, 0xF1, 0xF2, 0xF3
GATE, MODE, LIVES = 0x7F, 0x39, 0x0361


def read_log(path, size):
    out = {}
    for line in open(path):
        p = line.split()
        if len(p) < 3 or (size and p[1] != size):
            continue
        if size is None:
            size = p[1]
        if p[1] != size:
            continue
        why = ""
        if 'why="' in line:
            why = line.split('why="', 1)[1].split('"', 1)[0]
        kind = ""
        if " kind=" in line:
            kind = line.split(" kind=", 1)[1].split()[0]
        out[int(p[0])] = (p[2] == "wide=1", why, " flat=1" in line, kind)
    return out, size


def frames_ram(path):
    data = open(path, "rb").read()
    return [data[i : i + 0x800] for i in range(0, len(data) - 0x7FF, 0x800)]


def in_land(r):
    return r[LAND] < 5 and r[HUD_SPLIT] != 0


def gameplay(rams):
    play = [in_land(r) or (r[LAND] == 5 and r[HUD_SPLIT] != 0) for r in rams]
    out = list(play)
    i = 0
    while i < len(rams):
        if play[i]:
            i += 1
            continue
        j = i
        while j < len(rams) and not play[j]:
            j += 1
        between = i > 0 and j < len(rams) and play[i - 1] and play[j]
        same_land = between and rams[i - 1][LAND] == rams[j][LAND] and rams[i - 1][LAND] < 5
        if same_land and all(rams[k][LAND] == rams[i - 1][LAND] for k in range(i, j)):
            for k in range(i, j):
                out[k] = True
        i = j
    return out


def cause(r, why, flat):
    if r[PPU_OFF]:
        return "blanked (black)"
    if flat:
        return "flat (one colour)"
    if r[PPU_OFF]:
        return "blanked (black)"
    if r[PAUSE]:
        return "paused"
    if r[ROW_SCROLL]:
        return "row scroll"
    if r[LAND] == 5:
        return "boss pan"
    if r[BOSS] & 0x80:
        return "boss fight"
    if r[SCENE] & 0x02:
        return "scripted camera"
    if r[BG_OFF]:
        return "background off"
    if not r[HUD_SPLIT]:
        return "no HUD split"
    return "picture: " + (why or "?")


def stretches(log, rams, play, show_all):
    out = []
    cur = None
    for f in range(min(len(rams), max(log) + 1 if log else 0)):
        if f not in log or not play[f]:
            cur = None
            continue
        wide, why, flat, kind = log[f]
        key = ("wide " + kind if kind else "wide") if wide else cause(rams[f], why, flat)
        if wide and not show_all:
            cur = None
            continue
        if cur and cur["cause"] == key and cur["last"] == f - 1 and (r := rams[f])[ROW] == cur["row"]:
            cur["last"] = f
            continue
        r = rams[f]
        cur = {
            "cause": key,
            "first": f,
            "last": f,
            "land": r[LAND],
            "row": r[ROW],
            "camera": (r[CAMERA_PAGE] & 7) * 256 + r[CAMERA_X],
            "why": why,
        }
        out.append(cur)
    return out


def main():
    args = sys.argv[1:]
    size = args[args.index("--size") + 1] if "--size" in args else None
    log, size = read_log(args[0], size)
    rams = frames_ram(args[1])
    if "--flat-from" in args:
        other, _ = read_log(args[args.index("--flat-from") + 1], size)
        log = {f: (v[0], v[1], other[f][2] if f in other else v[2], v[3]) for f, v in log.items()}
    play = gameplay(rams)
    runs = stretches(log, rams, play, "--all" in args)
    total = sum(1 for f in log if f < len(play) and play[f])
    wide = sum(1 for f in log if f < len(play) and play[f] and log[f][0])
    by = {}
    for s in runs:
        if s["cause"].startswith("wide"):
            continue
        n = s["last"] - s["first"] + 1
        b = by.setdefault(s["cause"], [0, 0])
        b[0] += 1
        b[1] += n
    nonwide = [f for f in log if f < len(play) and play[f] and not log[f][0]]
    dark = sum(1 for f in nonwide if rams[f][PPU_OFF] or log[f][2])
    print(
        f"{args[0]} {size}: gameplay frames {total}, wide {wide}, not wide {total - wide}"
        f" (blanked or one colour {dark}, visible {total - wide - dark})"
    )
    for c, (k, n) in sorted(by.items(), key=lambda kv: -kv[1][1]):
        print(f"  {c}: {k} stretches, {n} frames")
    for s in runs:
        n = s["last"] - s["first"] + 1
        print(
            f"  {s['first']}-{s['last']} ({n}) {s['cause']} land={s['land']} row={s['row']} camera={s['camera']}"
            + (f' why="{s["why"]}"' if s["why"] and not s["cause"].startswith("picture") else "")
        )
    if "--json" in args:
        json.dump(
            {"size": size, "gameplay": total, "wide": wide, "stretches": runs},
            open(args[args.index("--json") + 1], "w"),
            indent=1,
        )


if __name__ == "__main__":
    main()
