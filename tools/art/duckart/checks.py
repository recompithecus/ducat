"""Guardrail checks. Each is numeric, pass or fail, with a stable reason code. A failed frame cannot be packed.

Two kinds: picture checks need only the PNG and the 1x base (they also run on any outside PNG, such
as an earlier attempt); render checks also need the label map, roles and tones of the harness render.
"""

import numpy as np

from . import paint, rig
from .paint import N4, edge_mask, shift, thin_mask
from .project import art_len

N8 = N4 + ((-1, -1), (-1, 1), (1, -1), (1, 1))


def result(code, ok, value, limit, what, info=False):
    """One check. An information-only check never fails a frame; `within_limit` says what it measured."""
    out = {'id': code, 'pass': bool(ok) or info, 'value': value, 'limit': limit, 'what': what}
    if info:
        out['info'] = True
        out['within_limit'] = bool(ok)
    return out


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
    h, w = base.art_shape
    ok = rgba.shape[:2] == (h, w)
    return result(
        'CANVAS_NOT_2X',  # the code keeps its name at every scale
        ok,
        list(rgba.shape[1::-1]),
        [w, h],
        f'canvas is the 1x frame times {base.scale:g}, so the scaled anchor in the file name holds',
    )


def check_feet(rgba, base):
    mine = np.nonzero((rgba[:, :, 3] > 0).any(axis=1))[0]
    theirs = np.nonzero(base.alpha.any(axis=1))[0]
    want = art_len(int(theirs[-1]) + 1, base.scale) - 1
    got = int(mine[-1]) if len(mine) else -1
    return result(
        'FEET_OFF_LINE',
        got == want,
        got - want,
        0,
        'lowest opaque row against the scaled lowest row of the 1x frame, in art pixels',
    )


def check_alpha(rgba):
    values = sorted(int(v) for v in np.unique(rgba[:, :, 3]))
    return result('ALPHA_NOT_BINARY', set(values) <= {0, 255}, values, [0, 255], 'alpha values in the file')


def colors_of(rgba):
    px = rgba[rgba[:, :, 3] > 0][:, :3]
    return {tuple(int(v) for v in c) for c in np.unique(px, axis=0)} if len(px) else set()


def check_palette(rgba, palette, limit, least=0):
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
    if least:
        out.append(
            result('TOO_FEW_COLORS', len(used) >= least, len(used), least, 'opaque colours against the style target')
        )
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
    """Information only: new 2x art is not tied to the NES outline. The numbers stay in the report."""
    n = silhouette_numbers(rgba, base, limits['outside_tolerance'])
    if n is None:
        return []
    tol = limits['outside_tolerance']
    return [
        result(
            'SILHOUETTE_IOU_LOW',
            n['iou'] >= limits['iou_min'],
            n['iou'],
            limits['iou_min'],
            'information: overlap (IoU) of the opaque mask with the Scale2x base',
            info=True,
        ),
        result(
            'SILHOUETTE_OUTSIDE',
            n['outside'] <= limits['outside_px_max'],
            n['outside'],
            limits['outside_px_max'],
            f'information: opaque pixels more than {tol} art px outside the nearest-2x base',
            info=True,
        ),
        result(
            'SILHOUETTE_HOLES',
            n['holes'] == 0,
            n['holes'],
            0,
            f'information: transparent pixels more than {tol + 1} art px inside the nearest-2x base',
            info=True,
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
    out += check_palette(rgba, palette, limits['colors_max'], limits['colors_min'])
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
    blobs = int((block & near_edge).sum())
    if r.rig is not None:
        # a rig draws ink lines between parts; only the silhouette outline itself must stay 1 pixel
        own = r.role == paint.ROLE_OUTLINE
        block = own & shift(own, 0, -1) & shift(own, -1, 0) & shift(own, -1, -1)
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
            {'count': int(thick.sum()), 'at': blocks, 'ink_blocks_with_lines': blobs},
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
    """Per shaded piece: mean tone of the half facing the light minus the other half, in ramp steps."""
    out = {}
    lx, ly = recipe.light[0], recipe.light[1]
    for name, shaded in r.forms.items():
        for i, piece in enumerate(components(shaded)):
            fill = piece & (r.tone >= 0)
            if int(fill.sum()) < min_px:
                continue
            ys, xs = np.nonzero(piece)
            cols, rows = np.arange(piece.shape[1])[None, :], np.arange(piece.shape[0])[:, None]
            side = (cols - xs.mean()) * lx + (rows - ys.mean()) * ly
            lit, dark = fill & (side > 0), fill & (side <= 0)
            if lit.any() and dark.any():
                out[f'{name}#{i}'] = round(float(r.tone[lit].mean() - r.tone[dark].mean()), 3)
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


def edge_style(rgba, recipe):
    """How the silhouette edge is coloured, for a lineless style: the numbers `art style` prints for a
    reference sprite and the typed-edge checks hold a frame to.

    ink: share of edge pixels in the line colour. light: share in the lightest tone of a family that
    has two or more tones. tones: tones of each family that the picture uses. stray: colours in no family.
    """
    opaque = rgba[:, :, 3] > 0
    edge = edge_mask(opaque)
    n = max(int(edge.sum()), 1)
    families = recipe.style.get('families', {})
    ink = recipe.palette[recipe.style['ink']] if recipe.style.get('ink') else None
    count = {}
    for c in rgba[edge][:, :3]:
        c = tuple(int(v) for v in c)
        count[c] = count.get(c, 0) + 1
    used = colors_of(rgba)
    light = {recipe.palette[t[-1]] for t in families.values() if len(t) > 1}
    known = {recipe.palette[c] for t in families.values() for c in t} | ({ink} if ink else set())
    return {
        'edge_px': int(edge.sum()),
        'ink': round(count.get(ink, 0) / n, 3),
        'light': round(sum(v for c, v in count.items() if c in light) / n, 3),
        'tones': {k: sum(1 for c in t if recipe.palette[c] in used) for k, t in families.items()},
        'stray': sorted('#%02x%02x%02x' % c for c in used - known),
        'colors': len(used),
    }


def check_edge_style(r, recipe, limits):
    """Typed edges: the edge treatment against limits measured on the style target."""
    s = edge_style(r.rgba, recipe)
    over = {k: v for k, v in s['tones'].items() if v > limits['family_tones_max']}
    return [
        result(
            'EDGE_INK_SHARE',
            limits['edge_ink_min'] <= s['ink'] <= limits['edge_ink_max'],
            s['ink'],
            [limits['edge_ink_min'], limits['edge_ink_max']],
            'share of the silhouette edge in the line colour (a lineless style: ink only where the material is dark)',
        ),
        result(
            'EDGE_LIGHT_SHARE',
            s['light'] <= limits['edge_light_max'],
            s['light'],
            limits['edge_light_max'],
            'share of the silhouette edge in the lightest tone of its family (edges carry the shadow tone)',
        ),
        result(
            'FAMILY_TONES',
            not over and not s['stray'],
            {'tones': s['tones'], 'stray': s['stray']},
            limits['family_tones_max'],
            'tones used per colour family, and colours that are in no family of [style.families]',
        ),
    ]


def render_checks(r, frame, recipe, limits):
    exempt = (r.role == paint.ROLE_STAMP) | (r.role == paint.ROLE_PATCH) | np.isin(r.labels, recipe.detail_letters())
    out = [check_orphans(r.rgba, limits['orphans_max'], exempt)]
    out += check_edge_style(r, recipe, limits) if recipe.typed else check_outline(r, recipe, limits)
    out += check_shading(r, recipe, limits)
    if r.rig is None:  # a rig frame has its own required placements; letters and stamps belong to traced frames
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


def luma(c):
    return 0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2]


def hue_sat(c):
    r, g, b = (v / 255.0 for v in c)
    hi, lo = max(r, g, b), min(r, g, b)
    if hi == lo:
        return 0.0, 0.0
    d = hi - lo
    if hi == r:
        h = ((g - b) / d) % 6
    elif hi == g:
        h = (b - r) / d + 2
    else:
        h = (r - g) / d + 4
    return h * 60.0, d / hi


def separated(a, b, limits, scale=1.0):
    """Two colours read as two things: enough luma difference, or enough hue difference when both are saturated."""
    if abs(luma(a) - luma(b)) >= limits['contrast_luma_min'] * scale:
        return True
    (ha, sa), (hb, sb) = hue_sat(a), hue_sat(b)
    turn = abs(ha - hb)
    return sa >= 0.25 and sb >= 0.25 and min(turn, 360 - turn) >= limits['contrast_hue_min'] * scale


def border_contrast(r, a, b, limits):
    """(border length, share of it that is separated) between two masks, over 4-connected pixel pairs.

    A pair of two line or outline pixels counts as separated: the line is the separation. Where one
    of the two is a line pixel, the fill beside it needs half the difference.
    """
    total = ok = 0
    inked = (r.role == paint.ROLE_LINE) | (r.role == paint.ROLE_OUTLINE)
    for dy, dx in N4:
        pairs = a & shift(b, dy, dx)  # the neighbour of a cell at (-dy, -dx) is in b
        for y, x in zip(*np.nonzero(pairs)):
            total += 1
            if inked[y, x] and inked[y - dy, x - dx]:
                ok += 1
            else:
                one = tuple(int(v) for v in r.rgba[y, x, :3])
                two = tuple(int(v) for v in r.rgba[y - dy, x - dx, :3])
                ok += separated(one, two, limits, 0.5 if inked[y, x] or inked[y - dy, x - dx] else 1.0)
    return total, (ok / total if total else 1.0)


def check_contrast(r, recipe, limits):
    """Touching parts must read apart: placed parts against each other, and named features against what is around them."""
    low = {}
    seen = {}
    opaque = r.rgba[:, :, 3] > 0
    pairs = []
    if r.rig is not None:
        insts = r.rig.instances
        for i, a in enumerate(insts):
            for b in insts[i + 1 :]:
                pairs.append((f'{a.name}|{b.name}', a.visible, b.visible))
    for name, letters in recipe.rig.get('features', {}).items():
        mask = opaque & np.isin(r.labels, [ord(c) for c in letters])
        pairs.append((f'feature {name}', mask, opaque & ~mask))
    for name, a, b in pairs:
        total, share = border_contrast(r, a, b, limits)
        if total >= limits['contrast_border_px']:
            seen[name] = round(share, 2)
            if share < limits['contrast_share_min']:
                low[name] = round(share, 2)
    limit = {
        'share': limits['contrast_share_min'],
        'luma': limits['contrast_luma_min'],
        'hue': limits['contrast_hue_min'],
    }
    return result(
        'CONTRAST_LOW',
        not low,
        {'low': low, 'all': seen},
        limit,
        'touching parts and named features: share of their common border where the two colours differ enough in luma or hue',
    )


def check_part_pixels(r):
    """A part's pixels are the same wherever it shows: the part painted alone, cell for cell."""
    info = r.rig
    differ = {}
    shown = {}
    for inst in info.instances:
        ys, xs = np.nonzero(inst.visible & ~info.touched)
        want = inst.rgb[ys - inst.origin[1], xs - inst.origin[0]]
        n = int((r.rgba[ys, xs, :3] != want).any(axis=1).sum())
        cells = int((inst.codes > 0).sum())
        shown[inst.name] = round(int(inst.visible.sum()) / max(cells, 1), 2)
        if n:
            differ[inst.name] = n
    free = int(((r.rgba[:, :, 3] > 0) & (info.inst < 0)).sum())
    return [
        result(
            'PART_PIXELS_DIFFER',
            not differ,
            {'differ': differ, 'share_shown': shown},
            0,
            'pixels of a placed part that differ from the part painted alone (lines between parts, the outline and counted patch pixels excepted)',
        ),
        result(
            'PIXEL_FROM_NO_PART',
            free <= r.patch_px,
            free,
            r.patch_px,
            'opaque pixels that come from no library part (only counted patch pixels may)',
        ),
    ]


def check_rig_structure(r, frame, base, recipe, limits):
    info = r.rig
    by_name = {i.name: i for i in info.instances}
    missing = [n for n in recipe.rig.get('required', []) if n not in by_name and n not in frame.absent]
    clipped = {i.name: i.clipped for i in info.instances if i.clipped}
    gaps = {}
    for a, b in recipe.rig.get('joints', []):
        if a in by_name and b in by_name:
            n = rig.touching(by_name[a].mask, by_name[b].mask)
            if n < limits['joint_min_px']:
                gaps[f'{a}|{b}'] = n
    pieces = len(components(dilate(r.rgba[:, :, 3] > 0, 1)))
    if pieces > 1:
        gaps['separate pieces of the figure'] = pieces
    variants = {i.name: {'part': i.part, 'variant': i.variant, 'flip': i.flip, 'rot': i.rot} for i in info.instances}
    return [
        result(
            'RIG_PART_MISSING',
            not missing,
            missing,
            [],
            'required placements that this frame lacks (a frame may declare one absent, with a reason)',
        ),
        result(
            'PART_CROSSES_CANVAS',
            not clipped,
            clipped,
            {},
            'cells of a placed part outside the canvas: grow [canvas] pad or move the part',
        ),
        result(
            'JOINT_GAP',
            not gaps,
            {'gaps': gaps, 'placed': variants},
            limits['joint_min_px'],
            'joint partners must touch or overlap by this many cells, and the figure must be one piece',
        ),
    ]


def check_landmarks(r, base, recipe, limits):
    """Art landmarks against the NES landmarks, and how far the art goes past the dumped 2x canvas."""
    info = r.rig
    off = {}
    seen = {}
    for art, spec in recipe.rig.get('match', {}).items():
        nes, tol = spec['nes'], spec.get('tol', limits['landmark_tol'])
        if art in r.landmarks and nes in info.nes:
            dx, dy = r.landmarks[art][0] - info.nes[nes][0], r.landmarks[art][1] - info.nes[nes][1]
            seen[art] = [dx, dy]
            if max(abs(dx), abs(dy)) > tol:
                off[art] = {'offset': [dx, dy], 'tol': tol}
    past = past_canvas(r, base)
    over = {k: v for k, v in past.items() if v > limits['past_canvas_max']}
    return [
        result(
            'LANDMARK_OFF',
            not off,
            {'off': off, 'offsets': seen},
            limits['landmark_tol'],
            'art landmark minus NES landmark, art px (largest of x and y against the tolerance)',
        ),
        result(
            'PAST_CANVAS',
            not over,
            past,
            limits['past_canvas_max'],
            'art pixels the figure goes past the dumped 2x canvas, per side (the canvas and the anchor in the file name grow with it)',
        ),
    ]


def _extent(r, what, axis):
    """Height or width in art px of the figure, or of the union of the named placements."""
    by_name = {i.name: i for i in r.rig.instances}
    if what == 'figure':
        mask = r.rgba[:, :, 3] > 0
    else:
        masks = [by_name[n].mask for n in what if n in by_name]
        if not masks:
            return 0
        mask = np.any(masks, axis=0)
    idx = np.nonzero(mask.any(axis=1 if axis == 'h' else 0))[0]
    return int(idx[-1] - idx[0] + 1) if len(idx) else 0


def check_proportions(r, frame, recipe, limits):
    """Each proportion is `of` over `to` (heights or widths) against a target measured on the references."""
    off = {}
    seen = {}
    for name, spec in recipe.rig.get('proportions', {}).items():
        if 'frames' in spec and frame.fid not in spec['frames']:
            continue
        axis = spec.get('axis', 'h')
        top, bottom = _extent(r, spec['of'], axis), _extent(r, spec['to'], spec.get('to_axis', axis))
        if top and bottom:
            ratio = round(top / bottom, 3)
            seen[name] = ratio
            if abs(ratio - spec['target']) > spec.get('tol', limits['proportion_tol']):
                off[name] = {'ratio': ratio, 'target': spec['target'], 'tol': spec.get('tol', limits['proportion_tol'])}
    what = 'size of one group of parts over another (or over the figure), against the target the recipe took from the references'
    return result('PROPORTION_OFF', not off, {'off': off, 'ratios': seen}, limits['proportion_tol'], what)


def check_fill(r, base, limits):
    """The figure uses its container: bounding box against the dumped canvas at art scale."""
    left, top, right, bottom = base.pad_art
    h, w = r.labels.shape
    fh = round(_extent(r, 'figure', 'h') / (h - top - bottom), 3)
    fw = round(_extent(r, 'figure', 'w') / (w - left - right), 3)
    ok = limits['fill_h_min'] <= fh <= limits['fill_h_max'] and limits['fill_w_min'] <= fw <= limits['fill_w_max']
    limit = {
        'height': [limits['fill_h_min'], limits['fill_h_max']],
        'width': [limits['fill_w_min'], limits['fill_w_max']],
    }
    return result(
        'FIGURE_FILL',
        ok,
        {'height': fh, 'width': fw},
        limit,
        'figure bounding box over the dumped 2x canvas, height and width',
    )


def check_variants(recipe, limits):
    count = {name: len(part.get('variants', {})) for name, part in recipe.parts.items()}
    over = {k: v for k, v in count.items() if v > limits['variants_max']}
    return result('TOO_MANY_VARIANTS', not over, count, limits['variants_max'], 'declared variants per library part')


def check_walk(ra, rb, recipe, limits, pair):
    """Neighbouring animation frames must differ in the leg landmarks: no frozen walk."""
    moves = {}
    for point in recipe.rig.get('motion', {}).get('points', []):
        if point in ra.landmarks and point in rb.landmarks:
            (ax, ay), (bx, by) = ra.landmarks[point], rb.landmarks[point]
            moves[point] = max(abs(ax - bx), abs(ay - by))
    best = max(moves.values()) if moves else 0
    declared = bool(recipe.rig.get('motion', {}).get('points'))
    return result(
        'WALK_FROZEN',
        best >= limits['walk_move_min'] or not declared,  # a rig without leg points (a flyer) has no walk
        {'pair': pair, 'moves': moves},
        limits['walk_move_min'],
        'largest move of a leg landmark between neighbouring animation frames, art px',
    )


def check_bob(seq, recipe, limits, anim):
    """The body rises and falls over the animation."""
    point = recipe.rig.get('motion', {}).get('bob')
    ys = [r.landmarks[point][1] for r in seq if point in r.landmarks]
    travel = max(ys) - min(ys) if ys else 0
    ok = not point or limits['bob_min'] <= travel <= limits['bob_max']
    return result(
        'BOB_OFF',
        ok,
        {'anim': anim, 'point': point, 'y': ys, 'travel': travel},
        [limits['bob_min'], limits['bob_max']],
        'vertical travel of the body point over the animation, art px',
    )


def past_canvas(r, base):
    left, top, right, bottom = base.pad_art
    h, w = r.labels.shape
    ys, xs = np.nonzero(r.rgba[:, :, 3] > 0)
    if not len(ys):
        return {'left': 0, 'top': 0, 'right': 0, 'bottom': 0}
    return {
        'left': max(0, left - int(xs.min())), 'top': max(0, top - int(ys.min())),
        'right': max(0, int(xs.max()) - (w - right - 1)), 'bottom': max(0, int(ys.max()) - (h - bottom - 1)),
    }  # fmt: skip


def check_pad(every, base, limits):
    """The canvas pad is what the frames use plus the slack, rounded up to a game pixel; no more."""
    need = {}
    for i, side in enumerate(('left', 'top', 'right', 'bottom')):
        used = max(past_canvas(r, base)[side] for r in every)
        need[side] = int(np.ceil((used + limits['pad_slack_max']) / base.scale - 1e-9)) if used else 0
        if (need[side] * base.scale) % 1:  # the pad must give whole art pixels
            need[side] += 1
    have = dict(zip(('left', 'top', 'right', 'bottom'), base.pad))
    loose = {k: {'pad': have[k], 'needed': need[k]} for k in have if have[k] > need[k]}
    return result(
        'CANVAS_PAD_LOOSE',
        not loose,
        {'pad': have, 'needed': need},
        limits['pad_slack_max'],
        'canvas pad in game pixels against what the frames go past the dumped canvas, plus the slack',
    )


def check_centre(r, base, limits):
    """The figure sits where the game's picture sits: box centres, art px, x and y."""
    ys, xs = np.nonzero(r.rgba[:, :, 3] > 0)
    by, bx = np.nonzero(base.alpha)
    if not len(ys) or not len(by):
        return result('CENTRE_OFF', False, None, limits['centre_tol'], 'the figure or the game frame is empty')
    mine = ((int(xs.min()) + int(xs.max()) + 1) / 2, (int(ys.min()) + int(ys.max()) + 1) / 2)
    s = base.scale
    theirs = ((int(bx.min()) + int(bx.max()) + 1) * s / 2, (int(by.min()) + int(by.max()) + 1) * s / 2)
    off = [round(mine[0] - theirs[0], 2), round(mine[1] - theirs[1], 2)]
    return result(
        'CENTRE_OFF',
        max(abs(off[0]), abs(off[1])) <= limits['centre_tol'],
        {'offset': off, 'art': list(mine), 'game': list(theirs)},
        limits['centre_tol'],
        'figure box centre minus the game frame box centre, art px',
    )


def check_fixed(r, ref, base, ref_base, recipe):
    """[rig] fixed placements (a body under moving wings): the same place about the anchor and the
    same pixels in every frame. Compared on the cells that show in both frames."""
    mine = {i.name: i for i in r.rig.instances}
    theirs = {i.name: i for i in ref.rig.instances}
    differ = {}
    shown = {}
    for name in recipe.rig.get('fixed', []):
        a, b = mine.get(name), theirs.get(name)
        if a is None or b is None:
            differ[name] = 'missing'
            continue
        pa = (a.origin[0] - base.art_anchor[0], a.origin[1] - base.art_anchor[1])
        pb = (b.origin[0] - ref_base.art_anchor[0], b.origin[1] - ref_base.art_anchor[1])
        if pa != pb or a.codes.shape != b.codes.shape:
            differ[name] = {'moved': [pa[0] - pb[0], pa[1] - pb[1]]}
            continue
        h, w = a.codes.shape
        both = np.zeros((h, w), dtype=bool)
        n = 0
        for y, x in zip(*np.nonzero(a.codes)):
            ya, xa, yb, xb = a.origin[1] + y, a.origin[0] + x, b.origin[1] + y, b.origin[0] + x
            in_a = 0 <= ya < r.rgba.shape[0] and 0 <= xa < r.rgba.shape[1] and a.visible[ya, xa]
            in_b = 0 <= yb < ref.rgba.shape[0] and 0 <= xb < ref.rgba.shape[1] and b.visible[yb, xb]
            if in_a and in_b:
                both[y, x] = True
                n += int((r.rgba[ya, xa] != ref.rgba[yb, xb]).any())
        shown[name] = round(int(both.sum()) / max(int((a.codes > 0).sum()), 1), 2)
        if n:
            differ[name] = {'pixels': n}
    return result(
        'FIXED_PART_DIFFERS',
        not differ,
        {'differ': differ, 'share_compared': shown},
        0,
        'fixed placements against the first frame: place about the anchor, and pixels where both frames show the part',
    )


def rig_checks(r, frame, base, recipe, limits):
    out = check_part_pixels(r)
    out.append(check_centre(r, base, limits))
    out += check_rig_structure(r, frame, base, recipe, limits)
    out += check_landmarks(r, base, recipe, limits)
    out.append(check_proportions(r, frame, recipe, limits))
    out.append(check_fill(r, base, limits))
    out.append(check_variants(recipe, limits))
    out.append(check_contrast(r, recipe, limits))
    return out
