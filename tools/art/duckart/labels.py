"""Frame files: the part-label grid (one letter per 1x pixel), landmarks, and the sparse patches."""

import tomllib
from dataclasses import dataclass, field

import numpy as np

from .project import ArtError

EMPTY = '.'
UNSURE = '?'


@dataclass
class Frame:
    fid: str
    rows: list  # strings, one per 1x row
    landmarks: dict = field(default_factory=dict)  # name -> [x, y] in 1x pixels (may be .5)
    absent: dict = field(default_factory=dict)  # part letter or stamp name -> reason
    flex: dict = field(default_factory=dict)  # rigid part letter that differs in this frame -> reason
    label_patches: list = field(default_factory=list)  # {at: [x, y] (2x), rows: [...], why}
    patches: list = field(default_factory=list)  # same shape, palette legend letters
    places: list = field(default_factory=list)  # rig placements, back to front

    def codes(self):
        """Label grid as an int array of code points; 0 is transparent."""
        a = np.array([[ord(c) for c in r] for r in self.rows], dtype=np.int32)
        a[a == ord(EMPTY)] = 0
        return a

    def patch_pixels(self):
        n = 0
        for p in self.label_patches + self.patches:
            n += sum(1 for r in p['rows'] for c in r if c != ' ')
        return n


def padded(frame, pad):
    """The frame on the grown canvas: label rows and landmarks moved by the pad (left, top, right, bottom)."""
    left, top, right, bottom = pad
    if not frame.rows:  # a rig frame without an NES label grid
        marks = {k: [v[0] + left, v[1] + top] for k, v in frame.landmarks.items()}
        return Frame(frame.fid, [], marks, frame.absent, frame.flex, frame.label_patches, frame.patches, frame.places)
    w = len(frame.rows[0]) + left + right
    rows = [EMPTY * w] * top + [EMPTY * left + r + EMPTY * right for r in frame.rows] + [EMPTY * w] * bottom
    marks = {k: [v[0] + left, v[1] + top] for k, v in frame.landmarks.items()}
    return Frame(frame.fid, rows, marks, frame.absent, frame.flex, frame.label_patches, frame.patches, frame.places)


def parse_frame(fid, text):
    try:
        d = tomllib.loads(text)
    except tomllib.TOMLDecodeError as e:
        raise ArtError(f'frames/{fid}.toml: {e}') from e
    rows = [r for r in d.get('labels', '').split('\n') if r != '']
    if not rows and not d.get('place'):
        raise ArtError(f'frames/{fid}.toml: no labels block (only a frame built from parts may leave it out)')
    for key in ('label_patch', 'patch'):
        for i, p in enumerate(d.get(key, [])):
            if 'at' not in p or 'rows' not in p or not p.get('why'):
                raise ArtError(f'frames/{fid}.toml: [[{key}]] {i} needs at, rows and why')
    return Frame(
        fid,
        rows,
        d.get('landmarks', {}),
        d.get('absent', {}),
        d.get('flex', {}),
        d.get('label_patch', []),
        d.get('patch', []),
        d.get('place', []),
    )


def load_frame(project, fid):
    f = project.frame_file(fid)
    if not f.exists():
        raise ArtError(f'{f} is missing: run `art label-seed {fid}`')
    return parse_frame(f.stem, f.read_text())


def validate(frame, base, known_labels):
    """Problems that stop a render: wrong size, cover differs from the base, unknown letters."""
    problems = []
    h, w = base.alpha.shape
    if len(frame.rows) != h:
        problems.append(f'{len(frame.rows)} label rows, the base has {h}')
    for y, r in enumerate(frame.rows):
        if len(r) != w:
            problems.append(f'row {y}: {len(r)} letters, the base is {w} wide')
            continue
        if y >= h:
            continue
        for x, c in enumerate(r):
            opaque = bool(base.alpha[y, x])
            if opaque and c == EMPTY:
                problems.append(f'row {y} col {x}: base pixel has no label')
            elif not opaque and c != EMPTY:
                problems.append(f'row {y} col {x}: label {c!r} on a transparent base pixel')
            elif c == UNSURE:
                problems.append(f'row {y} col {x}: still {UNSURE!r}, give it a part letter')
            elif c != EMPTY and c not in known_labels:
                problems.append(f'row {y} col {x}: letter {c!r} is in no recipe material')
    return problems


def write_frame(path, rows, tail=''):
    body = 'labels = """\n' + '\n'.join(rows) + '\n"""\n'
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(body + tail)


def set_row(path, row, text):
    """Replace one label row. The block is rewritten whole, so no string search can land elsewhere."""
    src = path.read_text()
    start = src.index('labels = """\n') + len('labels = """\n')
    end = src.index('\n"""', start)
    rows = src[start:end].split('\n')
    if not 0 <= row < len(rows):
        raise ArtError(f'row {row} is outside 0..{len(rows) - 1}')
    if len(text) != len(rows[row]):
        raise ArtError(f'row {row} is {len(rows[row])} letters wide, got {len(text)}')
    rows[row] = text
    path.write_text(src[:start] + '\n'.join(rows) + src[end:])


def _match_rule(rule, color, x, y, top, anchor_y):
    if rule.get('color', color) != color:
        return False
    if 'y' in rule and not rule['y'][0] <= y - top <= rule['y'][1]:
        return False
    if 'ay' in rule and not rule['ay'][0] <= y - anchor_y <= rule['ay'][1]:
        return False
    if 'x' in rule and not rule['x'][0] <= x <= rule['x'][1]:
        return False
    return True


def _spread(grid, alpha):
    """Give each unsure pixel the label of its nearest labelled pixel (4-connected, row-major ties)."""
    h, w = alpha.shape
    for _ in range(h + w):
        todo = [(y, x) for y in range(h) for x in range(w) if grid[y][x] == UNSURE]
        if not todo:
            break
        new = {}
        for y, x in todo:
            votes = {}
            for dy, dx in ((-1, 0), (0, -1), (0, 1), (1, 0)):
                yy, xx = y + dy, x + dx
                if 0 <= yy < h and 0 <= xx < w and grid[yy][xx] not in (EMPTY, UNSURE):
                    votes[grid[yy][xx]] = votes.get(grid[yy][xx], 0) + 1
            if votes:
                new[(y, x)] = sorted(votes.items(), key=lambda kv: (-kv[1], kv[0]))[0][0]
        if not new:
            break
        for (y, x), c in new.items():
            grid[y][x] = c


def seed(base, rules, like=None):
    """First label guess from the base colours and position.

    rules: list of {color, label, y?, ay?, x?} tried in order; `y` is rows below the top of the
    figure, `ay` rows relative to the anchor row. A pixel no rule matches gets the label of its
    nearest labelled neighbour. `like` is (other base, other frame): where a 3x3 patch of the other
    base equals this base under the best shift, its corrected label is copied.
    Returns (rows, stats).
    """
    h, w = base.alpha.shape
    ys = np.nonzero(base.alpha.any(axis=1))[0]
    top = int(ys[0]) if len(ys) else 0
    grid = [[EMPTY] * w for _ in range(h)]
    stats = {'copied': 0, 'by_rule': 0, 'spread': 0, 'shift': None}
    for y in range(h):
        for x in range(w):
            color = base.hex_at(x, y)
            if color is None:
                continue
            grid[y][x] = UNSURE
            for rule in rules:
                if _match_rule(rule, color, x, y, top, base.anchor[1]):
                    grid[y][x] = rule['label']
                    stats['by_rule'] += 1
                    break
    if like is not None:
        stats['copied'], stats['shift'] = _copy_like(base, grid, *like)
    stats['spread'] = sum(r.count(UNSURE) for r in grid)
    _spread(grid, base.alpha)
    return [''.join(r) for r in grid], stats


def _copy_like(base, grid, other, other_frame):
    def key(b):
        c = b.rgba.astype(np.int64)
        k = c[:, :, 0] * 65536 + c[:, :, 1] * 256 + c[:, :, 2]
        return np.where(b.alpha, k + 1, 0)

    a, o = key(base), key(other)
    h, w = a.shape
    oh, ow = o.shape
    best = None
    for dy in range(-4, 5):
        for dx in range(-4, 5):
            n = 0
            for y in range(h):
                yy = y + dy
                if not 0 <= yy < oh:
                    continue
                x0, x1 = max(0, -dx), min(w, ow - dx)
                if x1 > x0:
                    seg_a, seg_o = a[y, x0:x1], o[yy, x0 + dx : x1 + dx]
                    n += int(((seg_a == seg_o) & (seg_a > 0)).sum())
            if best is None or n > best[0]:
                best = (n, dy, dx)
    _, dy, dx = best
    copied = 0
    for y in range(h):
        for x in range(w):
            if not a[y, x]:
                continue
            same = True
            for yy in range(y - 1, y + 2):
                for xx in range(x - 1, x + 2):
                    va = a[yy, xx] if 0 <= yy < h and 0 <= xx < w else 0
                    oy, ox = yy + dy, xx + dx
                    vo = o[oy, ox] if 0 <= oy < oh and 0 <= ox < ow else 0
                    same = same and va == vo
            if same:
                grid[y][x] = other_frame.rows[y + dy][x + dx]
                copied += 1
    return copied, [dx, dy]


def text_view(base, frame=None):
    """The base as colour letters beside the labels, with row and column numbers."""
    colors = base.colors()
    letters = 'abcdefghijklmnop'
    h, w = base.alpha.shape
    head = '   ' + ''.join(str(x % 10) for x in range(w))
    lines = ['base colours: ' + ', '.join(f'{letters[i]}={c}' for i, c in enumerate(colors))]
    lines.append(head + ('   ' + head if frame else ''))
    for y in range(h):
        left = ''.join(letters[colors.index(base.hex_at(x, y))] if base.alpha[y, x] else EMPTY for x in range(w))
        line = f'{y:2d} {left}'
        if frame and y < len(frame.rows):
            line += f'   {y:2d} {frame.rows[y]}'
        lines.append(line)
    return '\n'.join(lines)
