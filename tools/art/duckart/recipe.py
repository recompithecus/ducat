"""The recipe: one text file that says how every frame is painted (palette, materials, stamps)."""

import tomllib
from dataclasses import dataclass, field

from .project import ArtError


def parse_hex(s):
    s = s.lstrip('#')
    if len(s) != 6:
        raise ArtError(f'colour {s!r} is not #rrggbb')
    return tuple(int(s[i : i + 2], 16) for i in (0, 2, 4))


@dataclass
class Material:
    name: str
    labels: str
    form: str
    ramp: list  # palette names, dark to light
    steps: list  # lambert thresholds between ramp entries
    outline: str
    line: str
    shade: str  # chord | flat
    flat_tone: int
    edge: bool  # false: no separation line is drawn around this part
    edge_color: str  # colour of the line this part draws on the parts behind it ('' = their own line colour)
    light_max: int  # the lit tones reach at most this far from the lit edge, in art px
    shadow_max: int


@dataclass
class Recipe:
    palette: dict  # name -> (r, g, b)
    legend: dict  # letter -> palette name
    materials: dict  # name -> Material
    light: tuple
    order: str  # label letters, front to back
    shadows: list
    landmarks: dict  # name -> "centroid:P"
    stamps: dict  # name -> {on, offset, rows, clip}
    required_parts: str
    required_stamps: list
    rigid_parts: str
    rigid_reference: str
    volume_groups: dict  # name -> label letters
    seed_rules: list
    by_label: dict = field(default_factory=dict)

    def material_of(self, letter):
        return self.by_label[letter]

    def rgb(self, name):
        return self.palette[name]

    def outline_colors(self):
        return {self.palette[m.outline] for m in self.materials.values()}

    def legend_rgb(self, letter, where):
        if letter not in self.legend:
            raise ArtError(f'{where}: letter {letter!r} is not in the recipe [legend]')
        return self.palette[self.legend[letter]]


def _material(name, d, palette):
    for key in ('labels', 'ramp', 'outline'):
        if key not in d:
            raise ArtError(f'recipe [materials.{name}]: {key} is missing')
    ramp = d['ramp']
    steps = d.get('steps', [])
    shade = d.get('shade', 'chord' if len(ramp) > 1 else 'flat')
    if shade not in ('chord', 'flat'):
        raise ArtError(f'recipe [materials.{name}]: shade is "chord" or "flat", got {shade!r}')
    if shade == 'chord' and len(steps) != len(ramp) - 1:
        raise ArtError(f'recipe [materials.{name}]: {len(ramp)} ramp colours need {len(ramp) - 1} steps')
    if list(steps) != sorted(steps):
        raise ArtError(f'recipe [materials.{name}]: steps must rise')
    line = d.get('line', ramp[0])
    for c in (
        list(ramp) + [d['outline']] + ([line] if line else []) + ([d['edge_color']] if d.get('edge_color') else [])
    ):
        if c not in palette:
            raise ArtError(f'recipe [materials.{name}]: colour {c!r} is not in [palette]')
    flat_tone = d.get('flat_tone', min(1, len(ramp) - 1))
    if not 0 <= flat_tone < len(ramp):
        raise ArtError(f'recipe [materials.{name}]: flat_tone {flat_tone} is outside the ramp')
    return Material(
        name,
        d['labels'],
        d.get('form', name),
        ramp,
        steps,
        d['outline'],
        line,
        shade,
        flat_tone,
        bool(d.get('edge', True)),
        d.get('edge_color', ''),
        int(d.get('light_max', 99)),
        int(d.get('shadow_max', 99)),
    )


def parse_recipe(text):
    try:
        d = tomllib.loads(text)
    except tomllib.TOMLDecodeError as e:
        raise ArtError(f'recipe.toml: {e}') from e
    palette = {k: parse_hex(v) for k, v in d.get('palette', {}).items()}
    if len(set(palette.values())) != len(palette):
        raise ArtError('recipe [palette]: two names have the same colour')
    materials = {k: _material(k, v, palette) for k, v in d.get('materials', {}).items()}
    by_label = {}
    for m in materials.values():
        for c in m.labels:
            if c in by_label:
                raise ArtError(f'recipe: label {c!r} is in materials {by_label[c].name} and {m.name}')
            by_label[c] = m
    legend = d.get('legend', {})
    for k, v in legend.items():
        if len(k) != 1 or v not in palette:
            raise ArtError(f'recipe [legend]: {k!r} = {v!r} needs one letter and a palette name')
    stamps = d.get('stamps', {})
    for name, s in stamps.items():
        if 'on' not in s or 'rows' not in s:
            raise ArtError(f'recipe [stamps.{name}]: on and rows are needed')
        for r in s['rows']:
            for c in r:
                if c != ' ' and c not in legend:
                    raise ArtError(f'recipe [stamps.{name}]: letter {c!r} is not in [legend]')
    light = tuple(float(v) for v in d.get('light', {}).get('dir', [-0.55, -0.65, 0.52]))
    norm = sum(v * v for v in light) ** 0.5
    req = d.get('required', {})
    for s in req.get('stamps', []):
        if s not in stamps:
            raise ArtError(f'recipe [required]: stamp {s!r} is not defined')
    order = d.get('order', ''.join(by_label))
    missing = [c for c in by_label if c not in order]
    if missing:
        raise ArtError(f'recipe: order lacks the labels {missing}')
    rigid = d.get('rigid', {})
    return Recipe(
        palette=palette,
        legend=legend,
        materials=materials,
        light=tuple(v / norm for v in light),
        order=order,
        shadows=d.get('shadow', []),
        landmarks=d.get('landmarks', {}),
        stamps=stamps,
        required_parts=req.get('parts', ''),
        required_stamps=req.get('stamps', []),
        rigid_parts=rigid.get('parts', ''),
        rigid_reference=rigid.get('reference', ''),
        volume_groups=d.get('volume', {}),
        seed_rules=d.get('seed', {}).get('rules', []),
        by_label=by_label,
    )


def load_recipe(project):
    f = project.root / 'recipe.toml'
    if not f.exists():
        raise ArtError(f'{f} is missing')
    return parse_recipe(f.read_text())
