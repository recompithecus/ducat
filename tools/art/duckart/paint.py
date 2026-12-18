"""Deterministic painter: label map (2x) + recipe -> RGBA. No randomness, no anti-aliasing."""

from dataclasses import dataclass, field

import numpy as np

from . import scale
from .project import ArtError, art_pos

ROLE_NONE, ROLE_FILL, ROLE_LINE, ROLE_OUTLINE, ROLE_STAMP, ROLE_PATCH = range(6)
N4 = ((-1, 0), (0, -1), (0, 1), (1, 0))
BRIDGE = 3  # art px of a part in front that the light walks under (a sleeve, a cane, a line)


@dataclass
class Render:
    rgba: np.ndarray
    labels: np.ndarray  # 2x label map, code points, 0 = transparent
    role: np.ndarray
    tone: np.ndarray  # ramp index of fill pixels, -1 elsewhere
    forms: dict  # piece name -> bool mask of one lit volume (a form, or a form of one placed part)
    landmarks: dict  # name -> (x, y) in art pixels
    stamps: dict = field(default_factory=dict)  # name -> list of (x, y, (r, g, b))
    patch_px: int = 0
    rig: object = None  # rig.RigInfo when the frame is built from library parts


def shift(mask, dy, dx, fill=False):
    """mask moved by (dy, dx); cells that enter from outside are `fill`."""
    out = np.full(mask.shape, fill, dtype=mask.dtype)
    h, w = mask.shape
    ys, yd = (slice(0, h - dy), slice(dy, h)) if dy >= 0 else (slice(-dy, h), slice(0, h + dy))
    xs, xd = (slice(0, w - dx), slice(dx, w)) if dx >= 0 else (slice(-dx, w), slice(0, w + dx))
    out[yd, xd] = mask[ys, xs]
    return out


def edge_mask(opaque):
    """Opaque cells with a transparent 4-neighbour; outside the canvas is transparent."""
    inner = opaque.copy()
    for dy, dx in N4:
        inner &= shift(opaque, dy, dx)
    return opaque & ~inner


def thin_mask(opaque):
    """Edge cells of features at most 2 cells thick: an outline on both sides would leave no fill."""
    edge = edge_mask(opaque)
    thin = np.zeros_like(opaque)
    for dy, dx in N4:
        open_side = ~shift(opaque, dy, dx)  # the neighbour at (-dy, -dx) is transparent
        behind = shift(opaque, -dy, -dx)  # the neighbour at (+dy, +dx)
        behind2 = shift(opaque, -2 * dy, -2 * dx)
        thin |= edge & open_side & (~behind | ~behind2)
    return thin


def ray_exit(mask, dy, dx):
    """Steps from each True cell along (dy, dx) until the ray leaves the mask (1 = the next cell is out)."""
    h, w = mask.shape
    reach = max(h, w) + 2
    pad = np.pad(mask, reach, constant_values=False)
    out = np.zeros(mask.shape, dtype=np.int32)
    alive = mask.copy()
    for i in range(1, reach):
        oy, ox = int(round(i * dy)), int(round(i * dx))
        inside = pad[reach + oy : reach + oy + h, reach + ox : reach + ox + w]
        left_now = alive & ~inside
        out[left_now] = i
        alive &= inside
        if not alive.any():
            break
    return out


def chord_light(walk, light):
    """Where each cell sits on the chord through it along the light: 1 at the lit edge, 0 at the far edge.

    Returns (value, steps to the lit edge, steps to the far edge). The value does not depend on the
    size of the form, so a small part and a large part both read as one lit volume.
    """
    k = max(abs(light[0]), abs(light[1]), 1e-9)
    ux, uy = light[0] / k, light[1] / k
    to_light = ray_exit(walk, uy, ux)
    to_dark = ray_exit(walk, -uy, -ux)
    total = np.maximum(to_light + to_dark - 1, 1)
    value = np.where(walk, (to_dark - 0.5) / total, 0.0)
    return np.round(value, 6), to_light, to_dark


def clean_tones(tone, mask):
    """Absorb tone cells that have no 4-neighbour of their own tone inside the mask (no speckles)."""
    tone = tone.copy()
    h, w = tone.shape
    for _ in range(4):
        changes = []
        for y, x in zip(*np.nonzero(mask)):
            around = [
                int(tone[y + dy, x + dx])
                for dy, dx in N4
                if 0 <= y + dy < h and 0 <= x + dx < w and mask[y + dy, x + dx]
            ]
            if around and int(tone[y, x]) not in around:
                best = sorted(set(around), key=lambda t: (-around.count(t), abs(t - int(tone[y, x])), t))[0]
                changes.append((y, x, best))
        if not changes:
            break
        for y, x, t in changes:
            tone[y, x] = t
    return tone


def upscale_labels(frame, recipe):
    """1x labels -> 2x label map (Scale2x), then the frame's sparse label patches."""
    lab = scale.scale2x(frame.codes(), 0)
    h, w = lab.shape
    for p in frame.label_patches:
        x0, y0 = p['at']
        for dy, row in enumerate(p['rows']):
            for dx, c in enumerate(row):
                if c == ' ':
                    continue
                y, x = y0 + dy, x0 + dx
                if not (0 <= y < h and 0 <= x < w):
                    raise ArtError(f'frame {frame.fid}: label patch at {p["at"]} leaves the canvas')
                if c != '.' and c not in recipe.by_label:
                    raise ArtError(f'frame {frame.fid}: label patch letter {c!r} is in no material')
                lab[y, x] = 0 if c == '.' else ord(c)
    return lab


def _fill(lab, recipe):
    h, w = lab.shape
    tone = np.full((h, w), -1, dtype=np.int32)
    forms = {}
    rank = {ord(c): i for i, c in enumerate(recipe.order)}
    for m in recipe.materials.values():
        mask = np.isin(lab, [ord(c) for c in m.labels])
        forms[m.form] = forms.get(m.form, np.zeros((h, w), bool)) | mask
    for form, fmask in forms.items():
        members = [m for m in recipe.materials.values() if m.form == form]
        if not fmask.any():
            continue
        # a narrow part in front does not cut the form: the light walks under it
        back = max(rank[ord(c)] for m in members for c in m.labels)
        in_front = np.isin(lab, [code for code, i in rank.items() if i < back])
        near = fmask.copy()
        for _ in range(BRIDGE):
            near |= shift(near, 1, 0) | shift(near, -1, 0) | shift(near, 0, 1) | shift(near, 0, -1)
        value, to_light, to_dark = chord_light(fmask | (in_front & near), recipe.light)
        for m in members:
            mask = np.isin(lab, [ord(c) for c in m.labels])
            if m.shade == 'flat':
                tone[mask] = m.flat_tone
                continue
            t = np.zeros((h, w), dtype=np.int32)
            for s in m.steps:
                t += value > s
            t[(t > m.flat_tone) & (to_light > m.light_max)] = m.flat_tone
            t[(t < m.flat_tone) & (to_dark > m.shadow_max)] = m.flat_tone
            tone[mask] = clean_tones(t, mask)[mask]
    return tone, forms


def _shadows(lab, tone, recipe):
    for s in recipe.shadows:
        src = np.isin(lab, [ord(c) for c in s['from']])
        dst = np.isin(lab, [ord(c) for c in s['onto']])
        cast = np.zeros_like(src)
        for i in range(1, int(s.get('n', 1)) + 1):
            cast |= shift(src, int(s.get('dy', 1)) * i, int(s.get('dx', 0)) * i)
        hit = cast & dst
        if 'tone' in s:
            tone[hit] = np.minimum(tone[hit], int(s['tone']))
        else:
            tone[hit] = np.maximum(tone[hit] - int(s.get('drop', 1)), 0)


def _lines(lab, recipe, rgb, role, outline=True):
    """Separation line on the part behind, where two forms meet; then the silhouette outline."""
    h, w = lab.shape
    opaque = lab > 0
    rank = {ord(c): i for i, c in enumerate(recipe.order)}
    form_of = {ord(c): m.form for c, m in recipe.by_label.items()}
    edged = {ord(c): m.edge for c, m in recipe.by_label.items()}
    for y, x in zip(*np.nonzero(opaque)):
        me = int(lab[y, x])
        mat = recipe.by_label[chr(me)]
        behind = None
        for dy, dx in N4:
            yy, xx = y + dy, x + dx
            other = int(lab[yy, xx]) if 0 <= yy < h and 0 <= xx < w else 0
            if other and form_of[other] != form_of[me] and rank[other] < rank[me] and edged[other]:
                front = recipe.by_label[chr(other)]
                if behind is None or rank[other] < behind[0]:
                    behind = (rank[other], front.edge_color or mat.line)
        if behind and behind[1]:
            rgb[y, x] = recipe.rgb(behind[1])
            role[y, x] = ROLE_LINE
    if outline:
        draw_outline(lab, recipe, rgb, role)


def draw_outline(lab, recipe, rgb, role):
    """The silhouette outline, 1 art pixel. A feature 2 px thick or less keeps its lit side as fill."""
    opaque = lab > 0
    edge = edge_mask(opaque)
    thin = thin_mask(opaque)
    shadow_side = ~shift(opaque, 0, -1) | ~shift(opaque, -1, 0)  # transparent to the right or below
    for y, x in zip(*np.nonzero(edge & (~thin | shadow_side))):
        rgb[y, x] = recipe.rgb(recipe.by_label[chr(int(lab[y, x]))].outline)
        role[y, x] = ROLE_OUTLINE


def absorb_orphans(rgb, lab, role, keep=None):
    """A fill or line pixel with no same-colour 8-neighbour takes the commonest colour around it.

    `keep` marks deliberate single pixels (a glint, a button) that stay.
    """
    h, w = lab.shape
    keep = np.zeros(lab.shape, dtype=bool) if keep is None else keep
    for _ in range(3):
        changes = []
        for y, x in zip(*np.nonzero(((role == ROLE_FILL) | (role == ROLE_LINE)) & ~keep)):
            mine = tuple(int(v) for v in rgb[y, x])
            same_part, anyone = [], []
            lonely = True
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    yy, xx = y + dy, x + dx
                    if (dy or dx) and 0 <= yy < h and 0 <= xx < w and lab[yy, xx]:
                        c = tuple(int(v) for v in rgb[yy, xx])
                        lonely = lonely and c != mine
                        if role[yy, xx] != ROLE_OUTLINE:
                            (same_part if lab[yy, xx] == lab[y, x] else anyone).append(c)
            pool = same_part or anyone
            if lonely and pool:
                changes.append((y, x, sorted(set(pool), key=lambda c: (-pool.count(c), c))[0]))
        if not changes:
            break
        for y, x, c in changes:
            rgb[y, x] = c
            role[y, x] = ROLE_FILL


def find_landmarks(lab, frame, recipe, scale=2):
    """Landmarks in art pixels: derived from the label map by the recipe, overridden by the frame."""
    out = {}
    for name, spec in recipe.landmarks.items():
        how, _, letters = spec.partition(':')
        ys, xs = np.nonzero(np.isin(lab, [ord(c) for c in letters]))
        if not len(ys):
            continue
        if how == 'centroid':
            out[name] = (int(round(xs.mean())), int(round(ys.mean())))
        elif how in ('left', 'right'):
            x = xs.min() if how == 'left' else xs.max()
            out[name] = (int(x), int(round(ys[xs == x].mean())))
        elif how in ('top', 'bottom'):
            y = ys.min() if how == 'top' else ys.max()
            out[name] = (int(round(xs[ys == y].mean())), int(y))
        elif how in ('topleft', 'bottomleft', 'topright', 'bottomright'):
            x = xs.min() if how.endswith('left') else xs.max()
            y = ys.min() if how.startswith('top') else ys.max()
            out[name] = (int(x), int(y))
        else:
            raise ArtError(f'recipe [landmarks] {name}: unknown rule {how!r}')
    for name, xy in frame.landmarks.items():
        out[name] = (art_pos(xy[0], scale), art_pos(xy[1], scale))
    return out


def _stamps(r, frame, recipe):
    h, w = r.labels.shape
    for name, s in recipe.stamps.items():
        if name in frame.absent or s['on'] not in r.landmarks:
            continue
        lx, ly = r.landmarks[s['on']]
        ox, oy = s.get('offset', [0, 0])
        placed = []
        for dy, row in enumerate(s['rows']):
            for dx, c in enumerate(row):
                if c == ' ':
                    continue
                x, y = lx + ox + dx, ly + oy + dy
                if not (0 <= y < h and 0 <= x < w):
                    continue
                if s.get('clip', True) and r.rgba[y, x, 3] == 0:
                    continue
                if s.get('keep_outline', True) and r.role[y, x] == ROLE_OUTLINE:
                    continue
                color = recipe.legend_rgb(c, f'stamp {name}')
                r.rgba[y, x] = (*color, 255)
                r.role[y, x] = ROLE_STAMP
                placed.append((x, y, color))
        r.stamps[name] = placed


def apply_patches(r, frame, recipe):
    h, w = r.labels.shape
    for p in frame.patches:
        x0, y0 = p['at']
        for dy, row in enumerate(p['rows']):
            for dx, c in enumerate(row):
                if c == ' ':
                    continue
                y, x = y0 + dy, x0 + dx
                if not (0 <= y < h and 0 <= x < w):
                    raise ArtError(f'frame {frame.fid}: patch at {p["at"]} leaves the canvas')
                if c == '.':
                    r.rgba[y, x] = (0, 0, 0, 0)
                    r.role[y, x] = ROLE_NONE
                else:
                    r.rgba[y, x] = (*recipe.legend_rgb(c, f'frame {frame.fid} patch'), 255)
                    r.role[y, x] = ROLE_PATCH


def paint_labels(lab, recipe, outline=True):
    """Label map -> (rgb, role, tone, forms): fill tones, cast shadows, lines, and the outline if asked."""
    h, w = lab.shape
    tone, forms = _fill(lab, recipe)
    _shadows(lab, tone, recipe)
    rgb = np.zeros((h, w, 3), dtype=np.uint8)
    role = np.zeros((h, w), dtype=np.int32)
    for y, x in zip(*np.nonzero(lab > 0)):
        m = recipe.by_label[chr(int(lab[y, x]))]
        rgb[y, x] = recipe.rgb(m.ramp[int(tone[y, x])])
        role[y, x] = ROLE_FILL
    if not recipe.typed:  # typed edges: the letters are the picture
        _lines(lab, recipe, rgb, role, outline)
        absorb_orphans(rgb, lab, role, np.isin(lab, recipe.detail_letters()))
    tone[role != ROLE_FILL] = -1
    return rgb, role, tone, forms


def render(frame, recipe):
    """Paint one traced frame (labels scaled 2x). Same frame and recipe give the same array."""
    lab = upscale_labels(frame, recipe)
    rgb, role, tone, forms = paint_labels(lab, recipe)
    rgba = np.dstack([rgb, np.where(lab > 0, 255, 0).astype(np.uint8)])
    shaded = {}
    for form, mask in forms.items():
        letters = [ord(c) for m in recipe.materials.values() if m.form == form and m.shade == 'chord' for c in m.labels]
        if letters:
            shaded[form] = np.isin(lab, letters)
    r = Render(rgba, lab, role, tone, shaded, find_landmarks(lab, frame, recipe))
    _stamps(r, frame, recipe)
    apply_patches(r, frame, recipe)
    r.tone[r.role != ROLE_FILL] = -1
    r.patch_px = frame.patch_pixels()
    return r
