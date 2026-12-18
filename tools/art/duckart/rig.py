"""Cut-out rig: every frame is built from library parts drawn once at 2x and posed by placements.

A part is a small label grid (one letter per art pixel) painted by the recipe like any label map.
A placement puts the part's pivot on a canvas point, mirrored or turned in 90-degree steps, never
rotated softly. The NES frame gives only the canvas, the ground line and landmarks.
"""

from dataclasses import dataclass, field

import numpy as np

from . import paint
from .paint import N4, ROLE_FILL, ROLE_LINE, ROLE_NONE, shift
from .project import ArtError, art_pos


@dataclass
class Instance:
    name: str  # placement name, unique in the frame
    part: str
    variant: str
    flip: bool
    rot: int
    origin: tuple  # canvas (x, y) of the grid's top-left cell
    codes: np.ndarray  # transformed label grid
    rgb: np.ndarray  # the part painted alone (fill and inner lines, no outline)
    role: np.ndarray
    tone: np.ndarray
    points: dict  # point name -> canvas (x, y)
    mask: np.ndarray = None  # canvas mask of every cell of the part, hidden ones too
    visible: np.ndarray = None  # canvas mask of the cells that show
    clipped: int = 0  # cells that fell outside the canvas


@dataclass
class RigInfo:
    instances: list
    inst: np.ndarray  # canvas map: index of the instance that shows, -1 = none
    touched: np.ndarray  # cells the composite changed (lines between parts, outline, patches)
    nes: dict = field(default_factory=dict)  # NES landmark name -> canvas (x, y)


def part_spec(recipe, part, variant, where):
    """(label grid as code points, pivot, points) of a part or one of its declared variants.

    A variant either changes some cells of the part (`at` + `rows`), or is a drawing of its own
    (`replace = true` with full `rows`, and its own `pivot` and `points` where they differ).
    """
    spec = recipe.parts.get(part)
    if spec is None:
        raise ArtError(f'{where}: part {part!r} is not in the recipe [parts]')
    rows = [list(r) for r in spec['rows']]
    pivot = tuple(spec.get('pivot', [0, 0]))
    points = {k: tuple(v) for k, v in spec.get('points', {}).items()}
    if variant:
        var = spec.get('variants', {}).get(variant)
        if var is None:
            raise ArtError(f'{where}: part {part!r} has no variant {variant!r}')
        if var.get('replace'):
            rows = [list(r) for r in var['rows']]
        else:
            x0, y0 = var.get('at', [0, 0])
            for dy, row in enumerate(var['rows']):
                for dx, c in enumerate(row):
                    if c != ' ':
                        rows[y0 + dy][x0 + dx] = c
        pivot = tuple(var.get('pivot', pivot))
        points.update({k: tuple(v) for k, v in var.get('points', {}).items()})
    a = np.array([[ord(c) for c in r] for r in rows], dtype=np.int32)
    a[a == ord('.')] = 0
    return a, pivot, points


def part_grid(recipe, part, variant, where):
    return part_spec(recipe, part, variant, where)[0]


def transform(codes, points, flip, rot):
    """Mirror left-right, then turn clockwise in 90-degree steps. Points follow their cells."""
    h, w = codes.shape
    pts = dict(points)
    if flip:
        codes = codes[:, ::-1]
        pts = {k: (w - 1 - x, y) for k, (x, y) in pts.items()}
    for _ in range(rot % 4):
        h, w = codes.shape
        codes = np.rot90(codes, -1)
        pts = {k: (h - 1 - y, x) for k, (x, y) in pts.items()}
    return np.ascontiguousarray(codes), pts


def build_instance(recipe, place, target, where):
    """One placement with its pivot on `target` (canvas x, y)."""
    part = place['part']
    variant, flip, rot = place.get('variant', ''), bool(place.get('flip', False)), int(place.get('rot', 0))
    if rot % 90:
        raise ArtError(f'{where}: rot is 0, 90, 180 or 270; a part is never rotated softly')
    grid, pivot, points = part_spec(recipe, part, variant, where)
    points['pivot'] = pivot
    codes, pts = transform(grid, points, flip, rot // 90)
    origin = (target[0] - pts['pivot'][0], target[1] - pts['pivot'][1])
    rgb, role, tone, _forms = paint.paint_labels(codes, recipe, outline=False)
    canvas_pts = {k: (origin[0] + x, origin[1] + y) for k, (x, y) in pts.items()}
    return Instance(place.get('name', part), part, variant, flip, rot, origin, codes, rgb, role, tone, canvas_pts)


def resolve(frame, recipe, marks, pad_px):
    """Build every placement. `at` is a point of the dumped 2x canvas; `on` is an NES landmark of the
    frame or a point of another placement ("torso.hip_near"), so parts hang on each other."""
    built = {}
    todo = list(enumerate(frame.places))
    names = [pl.get('name', pl['part']) for pl in frame.places]
    twice = sorted({n for n in names if names.count(n) > 1})
    if twice:
        raise ArtError(f'frame {frame.fid}: two placements are named {twice[0]!r}; give one a name')
    while todo:
        left = []
        for i, place in todo:
            ox, oy = place.get('offset', [0, 0])
            if 'at' in place:
                target = (place['at'][0] + pad_px[0], place['at'][1] + pad_px[1])
            elif place.get('on') in marks:
                target = (marks[place['on']][0] + ox, marks[place['on']][1] + oy)
            else:
                left.append((i, place))
                continue
            inst = build_instance(recipe, place, target, f'frame {frame.fid} place {i}')
            built[i] = inst
            for k, xy in inst.points.items():
                marks[f'{inst.name}.{k}'] = xy
        if len(left) == len(todo):
            i, place = left[0]
            raise ArtError(
                f'frame {frame.fid} place {i} ({place["part"]}): needs at = [x, y] or on = <an NES landmark '
                f'or "<placement>.<point>">; {place.get("on")!r} is not known'
            )
        todo = left
    return [built[i] for i in range(len(frame.places))]


def _stamp(r, info, i, inst):
    h, w = r.labels.shape
    inst.mask = np.zeros((h, w), dtype=bool)
    ys, xs = np.nonzero(inst.codes)
    for y, x in zip(ys, xs):
        cy, cx = inst.origin[1] + y, inst.origin[0] + x
        if not (0 <= cy < h and 0 <= cx < w):
            inst.clipped += 1
            continue
        inst.mask[cy, cx] = True
        r.labels[cy, cx] = inst.codes[y, x]
        r.rgba[cy, cx] = (*inst.rgb[y, x], 255)
        r.role[cy, cx] = inst.role[y, x]
        r.tone[cy, cx] = inst.tone[y, x]
        info.inst[cy, cx] = i


def _lines_between(r, info, recipe):
    """Where a part in front meets a part behind, the part behind takes a line pixel."""
    inst = info.inst
    h, w = inst.shape
    changes = []
    for y, x in zip(*np.nonzero(inst >= 0)):
        me = int(inst[y, x])
        front = None
        for dy, dx in N4:
            yy, xx = y + dy, x + dx
            if 0 <= yy < h and 0 <= xx < w and inst[yy, xx] > me:
                other = recipe.by_label[chr(int(r.labels[yy, xx]))]
                if other.edge:
                    front = other
        if front is not None:
            color = front.edge_color or recipe.rig.get('line') or recipe.by_label[chr(int(r.labels[y, x]))].line
            if color:
                changes.append((y, x, color))
    for y, x, color in changes:
        r.rgba[y, x, :3] = recipe.rgb(color)
        r.role[y, x] = ROLE_LINE
        info.touched[y, x] = True


def render(frame, recipe, shape, pad_px=(0, 0), scale=2):
    """Compose one frame from its placements on a canvas of `shape` (h, w) art pixels."""
    h, w = shape
    r = paint.Render(
        np.zeros((h, w, 4), dtype=np.uint8), np.zeros((h, w), dtype=np.int32), np.zeros((h, w), dtype=np.int32),
        np.full((h, w), -1, dtype=np.int32), {}, {},
    )  # fmt: skip
    info = RigInfo([], np.full((h, w), -1, dtype=np.int32), np.zeros((h, w), dtype=bool))
    info.nes = {k: (art_pos(v[0], scale), art_pos(v[1], scale)) for k, v in frame.landmarks.items()}
    marks = dict(info.nes)
    for i, inst in enumerate(resolve(frame, recipe, marks, pad_px)):
        _stamp(r, info, i, inst)
        info.instances.append(inst)
    for i, inst in enumerate(info.instances):
        inst.visible = info.inst == i
        for k, xy in inst.points.items():
            r.landmarks[f'{inst.name}.{k}'] = xy
    rgb, role = r.rgba[:, :, :3].copy(), r.role.copy()
    if not recipe.typed:  # typed edges: no line between parts, no outline, no pixel is absorbed
        _lines_between(r, info, recipe)
        rgb, role = r.rgba[:, :, :3].copy(), r.role.copy()
        paint.draw_outline(r.labels, recipe, rgb, role)
        paint.absorb_orphans(
            rgb, r.labels, role, np.isin(r.labels, recipe.detail_letters())
        )  # a speck left when its neighbours went under a part or the outline
    info.touched |= (role != r.role) | (rgb != r.rgba[:, :, :3]).any(axis=2)
    r.rgba[:, :, :3], r.role = rgb, role
    before = r.rgba.copy()
    paint.apply_patches(r, frame, recipe)
    info.touched |= (before != r.rgba).any(axis=2)
    r.tone[r.role != ROLE_FILL] = -1
    r.labels[r.role == ROLE_NONE] = 0
    for i, inst in enumerate(info.instances):
        for m in recipe.materials.values():
            if m.shade == 'chord':
                piece = inst.visible & np.isin(r.labels, [ord(c) for c in m.labels])
                if piece.any():
                    key = f'{inst.name}:{m.form}'
                    r.forms[key] = r.forms.get(key, np.zeros((h, w), bool)) | piece
    r.patch_px = frame.patch_pixels()
    r.rig = info
    return r


def touching(a, b):
    """Cells of mask a that overlap mask b or sit beside it (4-connected)."""
    near = b.copy()
    for dy, dx in N4:
        near |= shift(b, dy, dx)
    return int((a & near).sum())
