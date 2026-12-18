"""Looking tools: the agent must see its work. Every function returns a PIL image."""

import numpy as np
from PIL import Image, ImageDraw, ImageFont

from . import paint
from .project import ArtError

BG = (86, 98, 122)
BG2 = (70, 80, 100)
TEXT = (235, 235, 235)
PART_COLORS = [
    (230, 25, 75), (60, 180, 75), (255, 225, 25), (0, 130, 200), (245, 130, 48), (145, 30, 180), (70, 240, 240),
    (240, 50, 230), (210, 245, 60), (250, 190, 212), (0, 128, 128), (220, 190, 255), (170, 110, 40),
    (255, 250, 200), (128, 0, 0), (170, 255, 195), (128, 128, 0), (255, 215, 180), (0, 0, 128), (128, 128, 128),
    (255, 255, 255), (20, 20, 20),
]  # fmt: skip


def base_k(k, scale):
    """Enlargement of a 1x picture that matches art enlarged k times. At 1.5 the art factor must be even."""
    kb = k * scale
    if kb % 1:
        raise ArtError(f'--scale {k}: at art scale {scale:g} use an even number, so a game pixel is whole')
    return int(kb)


def font():
    return ImageFont.load_default()


def on_bg(rgba, k, bg=BG):
    """RGBA array -> RGB image enlarged k times (nearest) over a flat background."""
    im = Image.fromarray(rgba, 'RGBA').resize((rgba.shape[1] * k, rgba.shape[0] * k), Image.NEAREST)
    out = Image.new('RGB', im.size, bg)
    out.paste(im, (0, 0), im)
    return out


def ruler(im, k, cells_w, cells_h, every=4):
    """Add column and row numbers (in art pixels) around an enlarged image."""
    pad = 22
    out = Image.new('RGB', (im.width + pad, im.height + pad), BG2)
    out.paste(im, (pad, pad))
    d = ImageDraw.Draw(out)
    for x in range(0, cells_w, every):
        d.text((pad + x * k + 1, 6), str(x), fill=TEXT, font=font())
        d.line([(pad + x * k, 16), (pad + x * k, pad)], fill=TEXT)
    for y in range(0, cells_h, every):
        d.text((1, pad + y * k), str(y), fill=TEXT, font=font())
        d.line([(16, pad + y * k), (pad, pad + y * k)], fill=TEXT)
    return out


def grid(im, k, step, color=(0, 0, 0)):
    """Thin lines every `step` cells, blended at 25 %."""
    a = np.array(im).astype(np.float64)
    c = np.array(color, dtype=np.float64)
    for x in range(0, im.width, k * step):
        a[:, x] = a[:, x] * 0.75 + c * 0.25
    for y in range(0, im.height, k * step):
        a[y, :] = a[y, :] * 0.75 + c * 0.25
    return Image.fromarray(a.astype(np.uint8))


def part_overlay(labels, recipe, k):
    """The 2x label map, one flat colour per part letter, with a legend."""
    letters = [c for c in recipe.order if (labels == ord(c)).any()]
    h, w = labels.shape
    rgba = np.zeros((h, w, 4), dtype=np.uint8)
    for i, c in enumerate(letters):
        rgba[labels == ord(c)] = (*PART_COLORS[recipe.order.index(c) % len(PART_COLORS)], 255)
    im = on_bg(rgba, k)
    legend = Image.new('RGB', (im.width, 14 * ((len(letters) + 5) // 6) + 4), BG2)
    d = ImageDraw.Draw(legend)
    for i, c in enumerate(letters):
        x, y = (i % 6) * (im.width // 6), (i // 6) * 14 + 2
        d.rectangle([x + 2, y + 2, x + 10, y + 10], fill=PART_COLORS[recipe.order.index(c) % len(PART_COLORS)])
        d.text((x + 14, y), f'{c} {recipe.by_label[c].name}'[:9], fill=TEXT, font=font())
    return stack([im, legend], gap=0)


def diff_overlay(rgba, base, k):
    """Render over the nearest-2x base: green = added outside the base, red = base pixels removed."""
    mine = rgba[:, :, 3] > 0
    theirs = base.alpha_nearest()
    grey = rgba.copy()
    lum = (rgba[:, :, :3].astype(np.int32).sum(axis=2) // 3).astype(np.uint8)
    grey[:, :, 0] = grey[:, :, 1] = grey[:, :, 2] = lum // 2 + 60
    grey[mine & ~theirs] = (40, 230, 60, 255)
    grey[~mine & theirs] = (240, 40, 40, 255)
    return on_bg(grey, k)


def stack(images, gap=8, horizontal=False, bg=BG2):
    if horizontal:
        w = sum(i.width for i in images) + gap * (len(images) - 1)
        out = Image.new('RGB', (w, max(i.height for i in images)), bg)
        x = 0
        for i in images:
            out.paste(i, (x, 0))
            x += i.width + gap
        return out
    h = sum(i.height for i in images) + gap * (len(images) - 1)
    out = Image.new('RGB', (max(i.width for i in images), h), bg)
    y = 0
    for i in images:
        out.paste(i, (0, y))
        y += i.height + gap
    return out


def caption(im, text):
    bar = Image.new('RGB', (im.width, 14), BG2)
    ImageDraw.Draw(bar).text((2, 1), text, fill=TEXT, font=font())
    return stack([bar, im], gap=0)


def tone_map(r, k):
    """Ramp index of every fill pixel as a grey step; lines, outline, stamps and patches tinted."""
    h, w = r.tone.shape
    rgba = np.zeros((h, w, 4), dtype=np.uint8)
    top = max(int(r.tone.max()), 1)
    for y, x in zip(*np.nonzero(r.rgba[:, :, 3] > 0)):
        role = r.role[y, x]
        if role == paint.ROLE_FILL:
            g = 70 + int(170 * max(int(r.tone[y, x]), 0) / top)
            rgba[y, x] = (g, g, g, 255)
        elif role == paint.ROLE_OUTLINE:
            rgba[y, x] = (0, 0, 0, 255)
        elif role == paint.ROLE_LINE:
            rgba[y, x] = (40, 40, 90, 255)
        elif role == paint.ROLE_STAMP:
            rgba[y, x] = (240, 200, 40, 255)
        else:
            rgba[y, x] = (240, 60, 200, 255)
    return on_bg(rgba, k)


def reference_crop(path, box, height):
    """A crop of a style reference, scaled (nearest) to about `height`. Style and pose only."""
    im = Image.open(path).convert('RGB')
    if box:
        im = im.crop((box[0], box[1], box[0] + box[2], box[1] + box[3]))
    k = max(1, round(height / im.height))
    return im.resize((im.width * k, im.height * k), Image.NEAREST)


def look_sheet(r, base, recipe, refs, k=8):
    """One picture per frame: NES, render with grid and rulers, parts, diff, tones, references."""
    h, w = r.labels.shape
    kb = base_k(k, base.scale)
    bh, bw = base.rgba.shape[:2]
    nes = caption(ruler(grid(on_bg(base.rgba, kb), kb, 1), kb, bw, bh, every=2), 'NES 1x (rulers: 1x pixels)')
    if base.scale == 2:
        new = caption(ruler(grid(on_bg(r.rgba, k), k, 2), k, w, h), 'render (rulers: art pixels, grid: 1x pixels)')
    else:  # 3 art pixels per 2 game pixels: the grid marks every 2 game pixels
        new = caption(ruler(grid(on_bg(r.rgba, k), k, 3), k, w, h), 'render (rulers: art px, grid: 2 game px)')
    parts = caption(ruler(part_overlay(r.labels, recipe, k), k, w, h), 'parts')
    diff = caption(ruler(diff_overlay(r.rgba, base, k), k, w, h), 'diff: green added, red removed')
    tones = caption(
        ruler(tone_map(r, k), k, w, h), 'tones: grey fill, black outline, blue line, yellow stamp, pink patch'
    )
    small = caption(on_bg(r.rgba, 2), 'art x2')
    plain = caption(on_bg(r.rgba, k), 'render, no grid')
    row1 = stack([nes, new, parts], horizontal=True)
    row2 = [diff, tones, plain, small]
    for name, ref in refs.items():
        row2.append(caption(reference_crop(ref['path'], ref.get('crop'), h * k), f'ref {name} (style only)'))
    return stack([row1, stack(row2, horizontal=True)])


def big_view(r, k=10):
    """The render alone, large, with art-pixel rulers: for reading single pixels."""
    h, w = r.labels.shape
    return ruler(on_bg(r.rgba, k), k, w, h, every=2)


def compare_sheet(rows, k=4, scale=2):
    """rows: (label, base rgba, [(column name, art rgba or None), ...]). Equal scale: 1x at scale * k, art at k."""
    cells = []
    kb = base_k(k, scale)
    for label, nes, columns in rows:
        parts = [caption(on_bg(nes, kb), f'{label} NES')]
        for name, a in columns:
            if a is None:
                a = np.zeros((int(nes.shape[0] * scale), int(nes.shape[1] * scale), 4), dtype=np.uint8)
                name += ' (none)'
            parts.append(caption(on_bg(a, k), name))
        cells.append(stack(parts, horizontal=True, gap=12))
    return stack(cells, gap=12)


def parts_sheet(painted, refs, k=8, height=320):
    """painted: [(name, rgba)], each library part painted alone with its outline; then the reference crops."""
    cells = [caption(ruler(on_bg(a, k), k, a.shape[1], a.shape[0], every=4), name) for name, a in painted]
    rows, row, width = [], [], 0
    for c in cells:
        if row and width + c.width > 1500:
            rows.append(stack(row, horizontal=True))
            row, width = [], 0
        row.append(c)
        width += c.width + 8
    if row:
        rows.append(stack(row, horizontal=True))
    crops = [
        caption(reference_crop(r['path'], r.get('crop'), height), f'ref {n} (style only)') for n, r in refs.items()
    ]
    if crops:
        rows.append(stack(crops, horizontal=True))
    return stack(rows)


def gif_frames(renders, k=4, bg=BG):
    """Frames on one canvas, anchors aligned. renders: list of (rgba, anchor (x, y) in art px)."""
    left = max(a[0] for _, a in renders)
    top = max(a[1] for _, a in renders)
    right = max(r.shape[1] - a[0] for r, a in renders)
    bottom = max(r.shape[0] - a[1] for r, a in renders)
    out = []
    for rgba, a in renders:
        canvas = np.zeros((top + bottom, left + right, 4), dtype=np.uint8)
        y, x = top - a[1], left - a[0]
        canvas[y : y + rgba.shape[0], x : x + rgba.shape[1]] = rgba
        out.append(on_bg(canvas, k, bg))
    return out


def room(tilemap_text, tiles_dir):
    """The dumped room picture at 1x from its tile map (rows of letters, then `letter key n` lines)."""
    rows, keys = [], {}
    for line in tilemap_text.splitlines():
        parts = line.split()
        if len(parts) == 2 and parts[0].isdigit():
            rows.append(parts[1])
        elif len(parts) >= 2 and len(parts[0]) == 1:
            keys[parts[0]] = parts[1]
    cache = {}
    size = None
    for c, key in keys.items():
        f = tiles_dir / f'{key}.png'
        if f.exists():
            cache[c] = Image.open(f).convert('RGB')
            size = cache[c].size
    out = Image.new('RGB', (max(len(r) for r in rows) * size[0], len(rows) * size[1]), (0, 0, 0))
    for y, r in enumerate(rows):
        for x, c in enumerate(r):
            if c in cache:
                out.paste(cache[c], (x * size[0], y * size[1]))
    return out


def room_mock(room_1x, rgba, anchor, at, k=2, scale=2):
    """The art frame in the room. `at` is the anchor's place in 1x room pixels; the result is art size * k.

    The room is enlarged by base_k(k, scale), so a game pixel is whole on the result.
    """
    kb = base_k(k, scale)
    big = room_1x.resize((room_1x.width * kb, room_1x.height * kb), Image.NEAREST)
    sprite = Image.fromarray(rgba, 'RGBA')
    sprite = sprite.resize((sprite.width * k, sprite.height * k), Image.NEAREST)
    big.paste(sprite, (at[0] * kb - anchor[0] * k, at[1] * kb - anchor[1] * k), sprite)
    return big


def measure_view(path, crop, marks, k=3):
    """A reference crop with rulers in its own pixels and the typed marks drawn, to check them by eye."""
    im = Image.open(path).convert('RGB')
    x0, y0, w, h = crop if crop else (0, 0, im.width, im.height)
    im = im.crop((x0, y0, x0 + w, y0 + h)).resize((w * k, h * k), Image.NEAREST)
    d = ImageDraw.Draw(im)
    for name, v in marks.items():
        if name.endswith(('_top', '_bottom')):
            d.line([(0, (v - y0) * k), (im.width, (v - y0) * k)], fill=(255, 0, 255))
            d.text((2, (v - y0) * k + 1), name, fill=(255, 0, 255), font=font())
        else:
            d.line([((v - x0) * k, 0), ((v - x0) * k, im.height)], fill=(0, 255, 255))
            d.text(((v - x0) * k + 2, 2 + 10 * (len(name) % 5)), name, fill=(0, 255, 255), font=font())
    pad = 26
    out = Image.new('RGB', (im.width + pad, im.height + pad), BG2)
    out.paste(im, (pad, pad))
    d = ImageDraw.Draw(out)
    for x in range(0, w, 10):
        d.text((pad + x * k, 2 + 9 * ((x // 10) % 2)), str(x0 + x), fill=TEXT, font=font())
    for y in range(0, h, 10):
        d.text((0, pad + y * k - 4), str(y0 + y), fill=TEXT, font=font())
    return out


def side_by_side(left, right, gap=8):
    """Two pictures on one ground line (bottom aligned)."""
    out = Image.new('RGB', (left.width + gap + right.width, max(left.height, right.height)), BG2)
    out.paste(left, (0, out.height - left.height))
    out.paste(right, (left.width + gap, out.height - right.height))
    return out
