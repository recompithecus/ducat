"""Guardrail checks. Each is numeric, pass or fail, with a stable reason code. A failed frame cannot be packed.

Two kinds: picture checks need only the PNG and the 1x base (they also run on any outside PNG, such
as an earlier attempt); render checks also need the label map, roles and tones of the harness render.
"""

import numpy as np

from . import paint
from .paint import N4, edge_mask, shift, thin_mask

N8 = N4 + ((-1, -1), (-1, 1), (1, -1), (1, 1))


def result(code, ok, value, limit, what):
    return {'id': code, 'pass': bool(ok), 'value': value, 'limit': limit, 'what': what}


def dilate(mask, n):
    for _ in range(n):
        grown = mask.copy()
        for dy, dx in N8:
            grown |= shift(mask, dy, dx)
        mask = grown
    return mask


def erode(mask, n):
    return ~dilate(~mask, n)


def check_canvas(rgba, base):
    h, w = base.alpha.shape
    ok = rgba.shape[:2] == (2 * h, 2 * w)
    return result(
        'CANVAS_NOT_2X',
        ok,
        list(rgba.shape[1::-1]),
        [2 * w, 2 * h],
        'canvas is exactly twice the 1x frame, so the doubled anchor holds',
    )


def check_feet(rgba, base):
    mine = np.nonzero((rgba[:, :, 3] > 0).any(axis=1))[0]
    theirs = np.nonzero(base.alpha.any(axis=1))[0]
    want = int(theirs[-1]) * 2 + 1
    got = int(mine[-1]) if len(mine) else -1
    return result(
        'FEET_OFF_LINE',
        got == want,
        got - want,
        0,
        'lowest opaque row against the doubled lowest row of the 1x frame, in art pixels',
    )


def check_alpha(rgba):
    values = sorted(int(v) for v in np.unique(rgba[:, :, 3]))
    return result('ALPHA_NOT_BINARY', set(values) <= {0, 255}, values, [0, 255], 'alpha values in the file')


def colors_of(rgba):
    px = rgba[rgba[:, :, 3] > 0][:, :3]
    return {tuple(int(v) for v in c) for c in np.unique(px, axis=0)} if len(px) else set()


def check_palette(rgba, palette, limit):
    used = colors_of(rgba)
    out = []
    if palette is not None:
        stray = sorted(used - set(palette.values()))
        out.append(
            result(
                'COLOR_OUTSIDE_PALETTE',
                not stray,
                ['#%02x%02x%02x' % c for c in stray],
                [],
                'opaque colours that the recipe palette lacks',
            )
        )
    out.append(result('TOO_MANY_COLORS', len(used) <= limit, len(used), limit, 'opaque colours in the frame'))
    return out


def silhouette_numbers(rgba, base, tolerance):
    mine = rgba[:, :, 3] > 0
    if mine.shape != base.alpha_epx().shape:
        return None
    epx = base.alpha_epx()
    near = base.alpha_nearest()
    union = int((mine | epx).sum())
    return {
        'iou': round(float((mine & epx).sum()) / union, 4) if union else 0.0,
        'outside': int((mine & ~dilate(near, tolerance)).sum()),
        'holes': int((~mine & erode(near, tolerance + 1)).sum()),
    }


def check_silhouette(rgba, base, limits):
    n = silhouette_numbers(rgba, base, limits['outside_tolerance'])
    if n is None:
        return []
    return [
        result(
            'SILHOUETTE_IOU_LOW',
            n['iou'] >= limits['iou_min'],
            n['iou'],
            limits['iou_min'],
            'overlap (IoU) of the opaque mask with the EPX 2x base',
        ),
        result(
            'SILHOUETTE_OUTSIDE',
            n['outside'] <= limits['outside_px_max'],
            n['outside'],
            limits['outside_px_max'],
            f'opaque pixels more than {limits["outside_tolerance"]} art px outside the nearest-2x base (frame too wide)',
        ),
        result(
            'SILHOUETTE_HOLES',
            n['holes'] == 0,
            n['holes'],
            0,
            f'transparent pixels more than {limits["outside_tolerance"] + 1} art px inside the nearest-2x base',
        ),
    ]


def orphan_mask(rgba):
    """Opaque pixels with no 8-neighbour of the same colour."""
    opaque = rgba[:, :, 3] > 0
    key = rgba[:, :, 0].astype(np.int64) * 65536 + rgba[:, :, 1].astype(np.int64) * 256 + rgba[:, :, 2]
    key = np.where(opaque, key, -1)
    lonely = opaque.copy()
    for dy, dx in N8:
        lonely &= shift(key, dy, dx, fill=-2) != key
    return lonely


def check_orphans(rgba, limit, exempt=None):
    lonely = orphan_mask(rgba)
    if exempt is not None:
        lonely &= ~exempt
    where = [[int(x), int(y)] for y, x in zip(*np.nonzero(lonely))][:12]
    return result(
        'ORPHAN_PIXELS',
        int(lonely.sum()) <= limit,
        {'count': int(lonely.sum()), 'at': where},
        limit,
        'pixels with no same-colour neighbour (8-connected); stamp and patch pixels are exempt',
    )


def _runs(profile):
    """Run lengths of a profile and the step between consecutive runs."""
    runs, steps = [], []
    n = 1
    for a, b in zip(profile, profile[1:]):
        if a == b:
            n += 1
        else:
            runs.append(n)
            steps.append(b - a)
            n = 1
    runs.append(n)
    return runs, steps


def jaggies(opaque):
    """Uneven run lengths on the four outer profiles, as a list of [x, y] places.

    Along a clean curve the run lengths change one way (5, 3, 2, 1, 1). Run lengths that go up and
    down and up again (3, 1, 3, 1) while the edge keeps stepping the same way by one pixel are a
    jaggy. One short run between two long ones (a cut corner) is not counted, and neither is a step
    of 2 or more (that is a new feature, not a curve).
    """
    found = []
    for flipped, mask in ((False, opaque), (True, opaque.T)):
        idx = np.nonzero(mask.any(axis=1))[0]
        if not len(idx):
            continue
        for first in (True, False):
            profile = [int(np.nonzero(mask[i])[0][0 if first else -1]) for i in idx]
            runs, steps = _runs(profile)
            starts = [int(idx[0]) + sum(runs[:i]) for i in range(len(runs))]
            for i in range(1, len(runs) - 2):
                unit = abs(steps[i - 1]) == abs(steps[i]) == abs(steps[i + 1]) == 1
                same_way = unit and (steps[i - 1] > 0) == (steps[i] > 0) == (steps[i + 1] > 0)
                dip = runs[i] < runs[i - 1] and runs[i] < runs[i + 1] and runs[i + 1] > runs[i + 2]
                bump = runs[i] > runs[i - 1] and runs[i] > runs[i + 1] and runs[i + 1] < runs[i + 2]
                if same_way and (dip or bump):
                    along, across = starts[i], profile[starts[i] - int(idx[0])]
                    found.append([along, across] if flipped else [across, along])
    return found


def jaggy_count(opaque):
    return len(jaggies(opaque))


def check_jaggies(rgba, limit):
    found = jaggies(rgba[:, :, 3] > 0)
    return result(
        'JAGGIES',
        len(found) <= limit,
        {'count': len(found), 'at': found[:12]},
        limit,
        'places on the outer profiles where run lengths go up, down and up again on a one-pixel staircase',
    )


def picture_checks(rgba, base, limits, palette=None):
    """Checks that need no render data. Works on any PNG for this base."""
    out = [check_canvas(rgba, base), check_alpha(rgba)]
    if not out[0]['pass']:
        return out
    out.append(check_feet(rgba, base))
    out += check_palette(rgba, palette, limits['colors_max'])
    out += check_silhouette(rgba, base, limits)
    out.append(check_jaggies(rgba, limits['jaggies_max']))
    return out


def check_outline(r, recipe, limits):
    opaque = r.rgba[:, :, 3] > 0
    edge = edge_mask(opaque)
    thin = thin_mask(opaque)
    colors = recipe.outline_colors()
    is_outline = np.zeros_like(opaque)
    for c in colors:
        is_outline |= opaque & (r.rgba[:, :, 0] == c[0]) & (r.rgba[:, :, 1] == c[1]) & (r.rgba[:, :, 2] == c[2])
    gaps = edge & ~is_outline & ~thin
    block = is_outline & shift(is_outline, 0, -1) & shift(is_outline, -1, 0) & shift(is_outline, -1, -1)
    near_edge = edge | shift(edge, 0, -1) | shift(edge, -1, 0) | shift(edge, -1, -1)
    thick = block & near_edge
    where = [[int(x), int(y)] for y, x in zip(*np.nonzero(gaps))][:12]
    blocks = [[int(x), int(y)] for y, x in zip(*np.nonzero(thick))][:12]
    return [
        result(
            'OUTLINE_OPEN',
            int(gaps.sum()) <= limits['outline_open_max'],
            {'count': int(gaps.sum()), 'at': where},
            limits['outline_open_max'],
            'silhouette edge pixels that are not an outline colour (features 2 px thick or less are exempt)',
        ),
        result(
            'OUTLINE_THICK',
            int(thick.sum()) <= limits['outline_thick_max'],
            {'count': int(thick.sum()), 'at': blocks},
            limits['outline_thick_max'],
            '2x2 blocks of outline colour on the silhouette edge (the outline is 1 art pixel)',
        ),
    ]


def band_mask(r, min_len=4):
    """Fill pixels in a 1-pixel-wide tone band squeezed between a darker and a lighter tone."""
    t = r.tone
    out = np.zeros(t.shape, dtype=bool)
    lab = r.labels
    for axis in (0, 1):
        a = shift(t, 1, 0, fill=-1) if axis == 0 else shift(t, 0, 1, fill=-1)
        b = shift(t, -1, 0, fill=-1) if axis == 0 else shift(t, 0, -1, fill=-1)
        la = shift(lab, 1, 0) if axis == 0 else shift(lab, 0, 1)
        lb = shift(lab, -1, 0) if axis == 0 else shift(lab, 0, -1)
        squeezed = (t >= 0) & (a >= 0) & (b >= 0) & (la == lab) & (lb == lab)
        squeezed &= ((a < t) & (b > t)) | ((a > t) & (b < t))
        lines = squeezed if axis == 0 else squeezed.T
        keep = np.zeros_like(lines)
        for y in range(lines.shape[0]):
            x = 0
            while x < lines.shape[1]:
                if lines[y, x]:
                    e = x
                    while e < lines.shape[1] and lines[y, e]:
                        e += 1
                    if e - x >= min_len:
                        keep[y, x:e] = True
                    x = e
                else:
                    x += 1
        out |= keep if axis == 0 else keep.T
    return out


def components(mask):
    """4-connected components of a mask, in row-major order of their first cell."""
    seen = np.zeros_like(mask)
    out = []
    h, w = mask.shape
    for y0, x0 in zip(*np.nonzero(mask)):
        if seen[y0, x0]:
            continue
        comp = np.zeros_like(mask)
        todo = [(int(y0), int(x0))]
        seen[y0, x0] = True
        while todo:
            y, x = todo.pop()
            comp[y, x] = True
            for dy, dx in N4:
                yy, xx = y + dy, x + dx
                if 0 <= yy < h and 0 <= xx < w and mask[yy, xx] and not seen[yy, xx]:
                    seen[yy, xx] = True
                    todo.append((yy, xx))
        out.append(comp)
    return out


def pillow_numbers(r, recipe, min_px):
    """Per shaded form piece: mean tone of the half facing the light minus the other half, in ramp steps."""
    out = {}
    lx, ly = recipe.light[0], recipe.light[1]
    for form, mask in r.forms.items():
        members = [m for m in recipe.materials.values() if m.form == form and m.shade == 'chord']
        if not members:
            continue
        letters = [ord(c) for m in members for c in m.labels]
        shaded = np.isin(r.labels, letters)
        for i, piece in enumerate(components(shaded)):
            fill = piece & (r.tone >= 0)
            if int(fill.sum()) < min_px:
                continue
            ys, xs = np.nonzero(piece)
            side = (np.arange(mask.shape[1])[None, :] - xs.mean()) * lx + (
                np.arange(mask.shape[0])[:, None] - ys.mean()
            ) * ly
            lit, dark = fill & (side > 0), fill & (side <= 0)
            if lit.any() and dark.any():
                out[f'{form}#{i}'] = round(float(r.tone[lit].mean() - r.tone[dark].mean()), 3)
    return out


def check_shading(r, recipe, limits):
    bands = band_mask(r)
    where = [[int(x), int(y)] for y, x in zip(*np.nonzero(bands))][:12]
    pillow = pillow_numbers(r, recipe, limits['pillow_form_px'])
    flat = {k: v for k, v in pillow.items() if v < limits['pillow_min']}
    return [
        result(
            'BANDING',
            int(bands.sum()) <= limits['band_px_max'],
            {'count': int(bands.sum()), 'at': where},
            limits['band_px_max'],
            'pixels in 1-pixel-wide tone bands, 4 or more long, squeezed between a darker and a lighter tone',
        ),
        result(
            'PILLOW_SHADING',
            not flat,
            pillow,
            limits['pillow_min'],
            'per shaded form: mean ramp step of the half facing the light minus the other half; near 0 means the shading follows the outline, not the light',
        ),
    ]


def check_parts(r, frame, recipe, limits):
    missing = []
    for c in recipe.required_parts:
        if c in frame.absent:
            continue
        if int((r.labels == ord(c)).sum()) < limits['part_min_px']:
            missing.append(c)
    bad = {}
    for name in recipe.required_stamps:
        if name in frame.absent:
            continue
        want = sum(1 for row in recipe.stamps[name]['rows'] for c in row if c != ' ')
        placed = r.stamps.get(name, [])
        kept = sum(1 for x, y, c in placed if tuple(int(v) for v in r.rgba[y, x, :3]) == c and r.rgba[y, x, 3])
        share = round(kept / want, 3) if want else 0.0
        if share < limits['stamp_intact_min']:
            bad[name] = share
    return [
        result(
            'PART_MISSING',
            not missing,
            missing,
            [],
            f'required part letters with fewer than {limits["part_min_px"]} art px (a frame may declare one absent, with a reason)',
        ),
        result(
            'STAMP_MISSING',
            not bad,
            bad,
            limits['stamp_intact_min'],
            'required detail stamps: share of the stamp pixels that are in the final picture',
        ),
    ]


def check_patches(r, limits):
    return result(
        'TOO_MANY_PATCH_PIXELS',
        r.patch_px <= limits['patch_px_max'],
        r.patch_px,
        limits['patch_px_max'],
        'hand-typed pixels in this frame (label patches and colour patches)',
    )


def render_checks(r, frame, recipe, limits):
    exempt = (r.role == paint.ROLE_STAMP) | (r.role == paint.ROLE_PATCH)
    out = [check_orphans(r.rgba, limits['orphans_max'], exempt)]
    out += check_outline(r, recipe, limits)
    out += check_shading(r, recipe, limits)
    out += check_parts(r, frame, recipe, limits)
    out.append(check_patches(r, limits))
    return out


def part_stats(labels, letters):
    """Per letter: area and centroid on the 2x label map."""
    out = {}
    for c in letters:
        ys, xs = np.nonzero(labels == ord(c))
        if len(ys):
            out[c] = {'area': int(len(ys)), 'cx': float(xs.mean()), 'cy': float(ys.mean())}
    return out


def check_rigid(r, ref, recipe, limits, absent=()):
    """Rigid parts (the head) against the reference frame: same area, same place inside the group."""
    letters = [c for c in recipe.rigid_parts if c not in absent]
    a, b = part_stats(r.labels, letters), part_stats(ref.labels, letters)
    both = [c for c in letters if c in a and c in b]
    bad = {}
    if both:
        ax = np.mean([a[c]['cx'] for c in both]), np.mean([a[c]['cy'] for c in both])
        bx = np.mean([b[c]['cx'] for c in both]), np.mean([b[c]['cy'] for c in both])
    for c in both:
        area = abs(a[c]['area'] - b[c]['area']) / max(a[c]['area'], b[c]['area'])
        move = max(abs((a[c]['cx'] - ax[0]) - (b[c]['cx'] - bx[0])), abs((a[c]['cy'] - ax[1]) - (b[c]['cy'] - bx[1])))
        if area > limits['rigid_area_tol'] or move > limits['rigid_shift_max']:
            bad[c] = {'area_change': round(area, 3), 'shift': round(float(move), 2)}
    limit = {'area': limits['rigid_area_tol'], 'shift': limits['rigid_shift_max']}
    return result(
        'RIGID_PART_DRIFT',
        not bad,
        bad,
        limit,
        'rigid parts against the reference frame: area change, and shift inside the rigid group in art px',
    )


def check_volume(a, b, recipe, limits, pair):
    """Neighbouring animation frames. a and b are (base, frame, render).

    The whole figure may change only as much as the 1x frames change (the game's own animation);
    each group the recipe names under [volume] must keep its area.
    """
    (base_a, _fa, ra), (base_b, _fb, rb) = a, b
    bad = {}
    groups = {}
    for name, letters in recipe.volume_groups.items():
        na = int(np.isin(ra.labels, [ord(c) for c in letters]).sum())
        nb = int(np.isin(rb.labels, [ord(c) for c in letters]).sum())
        change = round(abs(na - nb) / max(na, nb, 1), 3)
        groups[name] = change
        if change > limits['volume_area_tol']:
            bad[name] = change
    mine = int((rb.rgba[:, :, 3] > 0).sum()) / max(int((ra.rgba[:, :, 3] > 0).sum()), 1)
    theirs = int(base_b.alpha.sum()) / max(int(base_a.alpha.sum()), 1)
    whole = round(abs(mine - theirs), 3)
    if whole > limits['volume_total_tol']:
        bad['whole figure'] = whole
    value = {'pair': pair, 'over': bad, 'groups': groups, 'whole_vs_base': whole, 'base_area_ratio': round(theirs, 3)}
    limit = {'group': limits['volume_area_tol'], 'whole_vs_base': limits['volume_total_tol']}
    return result(
        'VOLUME_DRIFT',
        not bad,
        value,
        limit,
        'between neighbouring animation frames: area change of each [volume] group, and the area ratio of the whole figure against the same ratio of the 1x frames',
    )
