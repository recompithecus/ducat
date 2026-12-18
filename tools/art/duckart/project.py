"""Project folder (not in Git: it holds art derived from the ROM): project.toml, recipe.toml, frames/."""

import hashlib
import math
import re
import tomllib
from dataclasses import dataclass, field
from pathlib import Path

import numpy as np
from PIL import Image

from . import scale

BASE_NAME = re.compile(r'^([0-9a-f]{2})_(\d+)_(\d+)$')
SCALES = (2, 1.5)  # art pixels per game pixel that the engine draws (docs/MODS.md "Denser art")


def art_len(n, scale):
    """Art pixels that cover n game pixels (rounded up: 1.5 x an odd length is not whole)."""
    return int(math.ceil(n * scale - 1e-9))


def art_pos(v, scale):
    """A game-pixel position (may be .5) in art pixels, to the nearest art pixel."""
    return int(round(v * scale))


def scale_tag(scale):
    return f'{scale:g}x'  # "2x", "1.5x": the pack folder is sprites@<tag>


DEFAULT_LIMITS = {
    'iou_min': 0.94,  # information only: silhouette overlap with the EPX 2x base
    'outside_px_max': 0,  # information only: opaque pixels further than outside_tolerance from the 2x base
    'outside_tolerance': 1,  # art pixels
    'landmark_tol': 4,  # rig: art landmark against the NES landmark, art pixels (a match may set its own)
    'past_canvas_max': 8,  # rig: art pixels a frame may go past the dumped 2x canvas, per side
    'joint_min_px': 3,  # rig: cells of a part that touch or overlap its joint partner
    'proportion_tol': 0.08,  # rig: a proportion against its target
    'fill_h_min': 0.8,  # rig: figure height over the dumped 2x canvas height
    'fill_h_max': 1.15,
    'fill_w_min': 0.7,  # rig: figure width over the dumped 2x canvas width
    'fill_w_max': 1.15,
    'walk_move_min': 4,  # rig: a leg landmark moves at least this far between neighbouring animation frames
    'bob_min': 1,  # rig: the body's vertical travel over an animation, art px
    'bob_max': 3,
    'variants_max': 4,  # rig: declared variants per part
    'pad_slack_max': 1,  # rig: art px of canvas pad beyond what the frames use, rounded up to a game pixel
    'contrast_luma_min': 28,  # touching parts: luma difference (0-255) across the border...
    'contrast_hue_min': 30,  # ...or hue difference in degrees, both colours saturated
    'contrast_share_min': 0.6,  # share of the border that must show one of the two
    'contrast_border_px': 6,  # only borders at least this long are tested
    'orphans_max': 0,
    'colors_max': 32,
    'colors_min': 0,  # fewer colours than the style target uses is also off-style
    'outline_open_max': 0,  # silhouette edge pixels that are not an outline colour
    'outline_thick_max': 0,  # 2x2 blocks of outline colour on the silhouette edge
    'jaggies_max': 0,  # zigzag run lengths on the outer profiles
    'band_px_max': 0,  # pixels in 1-pixel-wide tone bands 4 or more long
    'pillow_min': 0.15,  # lit half minus shadow half of a round form, in ramp steps
    'pillow_form_px': 60,  # only forms at least this large are tested
    'patch_px_max': 24,  # per-frame hand-typed pixels (label patches + colour patches)
    'stamp_intact_min': 0.9,
    'part_min_px': 2,
    'rigid_area_tol': 0.10,  # rigid parts: area against the reference frame
    'rigid_shift_max': 1,  # rigid parts: offset from the rigid group's centroid, art pixels
    'volume_area_tol': 0.35,  # [volume] groups: area between neighbouring animation frames
    'volume_total_tol': 0.05,  # whole figure: area ratio between neighbours, against the 1x frames' ratio
    'centre_tol': 99,  # rig: figure box centre against the game frame's box centre, art px (99 = not gated)
    'edge_ink_min': 0.0,  # typed edges: share of the silhouette edge that is ink...
    'edge_ink_max': 1.0,  # ...measured on the style target with `art style`
    'edge_light_max': 1.0,  # typed edges: share of the silhouette edge that is the lightest tone of its family
    'family_tones_max': 3,  # typed edges: tones of one colour family in a frame
}


class ArtError(Exception):
    """A problem with the inputs that the agent must fix; the message says where."""


@dataclass
class Base:
    """One dumped 1x frame."""

    name: str  # 04_12_20
    fid: str  # 04
    anchor: tuple  # (12, 20)
    rgba: np.ndarray  # h, w, 4 uint8
    pad: tuple = (0, 0, 0, 0)  # 1x pixels added left, top, right, bottom (the anchor already includes them)
    scale: float = 2  # art pixels per game pixel

    @property
    def art_shape(self):
        """(h, w) of the art canvas."""
        return (art_len(self.rgba.shape[0], self.scale), art_len(self.rgba.shape[1], self.scale))

    @property
    def art_anchor(self):
        return (art_pos(self.anchor[0], self.scale), art_pos(self.anchor[1], self.scale))

    @property
    def pad_art(self):
        """The pad in art pixels (left, top, right, bottom)."""
        return tuple(art_len(v, self.scale) for v in self.pad)

    @property
    def alpha(self):
        return self.rgba[:, :, 3] > 0

    @property
    def out_name(self):
        return f'{self.fid}_{self.art_anchor[0]}_{self.art_anchor[1]}'

    def colors(self):
        """Opaque colours in first-seen row-major order, as hex strings."""
        seen = []
        h, w = self.alpha.shape
        for y in range(h):
            for x in range(w):
                if self.rgba[y, x, 3]:
                    c = '#%02x%02x%02x' % tuple(int(v) for v in self.rgba[y, x, :3])
                    if c not in seen:
                        seen.append(c)
        return seen

    def hex_at(self, x, y):
        if not self.rgba[y, x, 3]:
            return None
        return '#%02x%02x%02x' % tuple(int(v) for v in self.rgba[y, x, :3])

    def alpha_epx(self):
        """The 1x silhouette at art size: Scale2x at 2x, nearest at any other scale."""
        if self.scale != 2:
            return self.alpha_nearest()
        return scale.scale2x(self.alpha.astype(np.int32), 0) > 0

    def alpha_nearest(self):
        return scale.nearest(self.alpha, self.scale)


@dataclass
class Project:
    root: Path
    cfg: dict
    limits: dict = field(default_factory=dict)

    @property
    def frames(self):
        return list(self.cfg.get('frames', []))

    @property
    def scale(self):
        """Art pixels per game pixel: 2 (default) or 1.5 (3 art pixels per 2 game pixels)."""
        value = self.cfg.get('scale', 2)
        if value not in SCALES:
            raise ArtError(f'project.toml: scale is one of {list(SCALES)}, got {value!r}')
        return value

    def path(self, key):
        """A path from project.toml, relative to the project folder."""
        value = self.cfg.get('paths', {}).get(key)
        if value is None:
            raise ArtError(f'project.toml: [paths] {key} is not set')
        return (self.root / value).resolve()

    def base_name(self, fid):
        for name in self.frames:
            if name == fid or name.startswith(fid + '_'):
                return name
        raise ArtError(f'frame {fid!r} is not in project.toml frames {self.frames}')

    def pad(self):
        """1x pixels the canvas grows by (left, top, right, bottom). Art may go past the dumped canvas."""
        pad = tuple(int(v) for v in self.cfg.get('canvas', {}).get('pad', [0, 0, 0, 0]))
        if len(pad) != 4 or min(pad) < 0:
            raise ArtError('project.toml [canvas] pad is [left, top, right, bottom] in 1x pixels')
        if any((v * self.scale) % 1 for v in pad):
            raise ArtError(
                f'project.toml [canvas] pad {list(pad)}: at scale {self.scale:g} each value must give whole art '
                'pixels (use even numbers of 1x pixels)'
            )
        return pad

    def base(self, fid, raw=False):
        """The dumped frame. Grown by [canvas] pad (anchor moved with it) unless raw is asked for."""
        name = self.base_name(fid)
        m = BASE_NAME.match(name)
        if not m:
            raise ArtError(f'frame name {name!r} is not <hex id>_<x>_<y>')
        png = self.root / 'base' / f'{name}.png'
        if not png.exists():
            raise ArtError(f'{png} is missing: run `art ingest` first')
        rgba = np.array(Image.open(png).convert('RGBA'))
        anchor = (int(m.group(2)), int(m.group(3)))
        left, top, right, bottom = (0, 0, 0, 0) if raw else self.pad()
        if left or top or right or bottom:
            rgba = np.pad(rgba, ((top, bottom), (left, right), (0, 0)))
            anchor = (anchor[0] + left, anchor[1] + top)
        return Base(name, m.group(1), anchor, rgba, (left, top, right, bottom), self.scale)

    def frame_file(self, fid):
        return self.root / 'frames' / f'{self.base(fid).fid}.toml'

    def out(self, *parts):
        p = self.root.joinpath('out', *parts)
        p.parent.mkdir(parents=True, exist_ok=True)
        return p

    def anims(self):
        return self.cfg.get('anims', {})


def load_project(root):
    root = Path(root)
    f = root / 'project.toml'
    if not f.exists():
        raise ArtError(f'{f} not found: --project must name a folder with project.toml')
    try:
        cfg = tomllib.loads(f.read_text())
    except tomllib.TOMLDecodeError as e:
        raise ArtError(f'project.toml: {e}') from e
    limits = dict(DEFAULT_LIMITS)
    unknown = set(cfg.get('limits', {})) - set(DEFAULT_LIMITS)
    if unknown:
        raise ArtError(f'project.toml [limits]: unknown keys {sorted(unknown)}')
    limits.update(cfg.get('limits', {}))
    return Project(root, cfg, limits)


def sha256_file(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def ingest(project):
    """Copy the dumped 1x frames into base/ and record their hashes. Returns the rows written."""
    dump = project.path('dump')
    rows = []
    (project.root / 'base').mkdir(parents=True, exist_ok=True)
    for name in project.frames:
        if not BASE_NAME.match(name):
            raise ArtError(f'frame name {name!r} is not <hex id>_<x>_<y>')
        src = dump / f'{name}.png'
        if not src.exists():
            raise ArtError(f'{src} is not in the dump')
        im = Image.open(src).convert('RGBA')
        alpha = set(np.unique(np.array(im)[:, :, 3]).tolist())
        if not alpha <= {0, 255}:
            raise ArtError(f'{src}: alpha values {sorted(alpha)}; a dump frame has only 0 and 255')
        dst = project.root / 'base' / f'{name}.png'
        im.save(dst)
        rows.append({'frame': name, 'size': list(im.size), 'sha256_source': sha256_file(src)})
    return rows
