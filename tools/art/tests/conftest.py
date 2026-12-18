"""Synthetic fixtures only: no ROM art is in Git. A 10x12 two-part figure stands in for a dumped frame."""

import sys
from pathlib import Path

import numpy as np
import pytest
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

COLORS = {'a': (0, 0, 0, 255), 'b': (255, 255, 255, 255), 'c': (200, 50, 0, 255), '.': (0, 0, 0, 0)}

FIGURE = [
    '..........',
    '...aaaa...',
    '..abbbba..',
    '..abbbba..',
    '..abbbba..',
    '...aaaa...',
    '..accccca.',
    '.acccccca.',
    '.acccccca.',
    '.acccccca.',
    '.acccccca.',
    '..aaaaaa..',
]

LABELS = [
    '..........',
    '...HHHH...',
    '..HHHHHH..',
    '..HHHHHH..',
    '..HHHHHH..',
    '...HHHH...',
    '..CCCCCCC.',
    '.CCCCCCCC.',
    '.CCCCCCCC.',
    '.CCCCCCCC.',
    '.CCCCCCCC.',
    '..CCCCCC..',
]

RECIPE = '''
order = "HC"
[light]
dir = [-0.55, -0.65, 0.52]
[palette]
ink = "#101018"
h0 = "#808080"
h1 = "#c0c0c0"
h2 = "#ffffff"
c0 = "#102080"
c1 = "#2040c0"
c2 = "#5080f0"
dot = "#ffd040"
[legend]
g = "dot"
k = "ink"
[materials.head]
labels = "H"
ramp = ["h0", "h1", "h2"]
steps = [0.3, 0.78]
outline = "ink"
[materials.coat]
labels = "C"
ramp = ["c0", "c1", "c2"]
steps = [0.3, 0.78]
outline = "ink"
[landmarks]
chest = "centroid:C"
[stamps.button]
on = "chest"
rows = ["gg", "gg"]
[required]
parts = "HC"
stamps = ["button"]
[rigid]
parts = "H"
reference = "01"
[volume]
body = "C"
[seed]
rules = [
  { color = "#ffffff", label = "H" },
  { color = "#c83200", label = "C" },
  { color = "#000000", label = "H", y = [0, 4] },
]
'''

PROJECT = '''
frames = ["01_5_8", "02_5_8"]
[paths]
dump = "dump"
[anims.walk]
frames = ["01", "02"]
hold = [8, 8]
[pack]
id = "test"
name = "Test pack"
'''


def figure_png(path, rows=FIGURE):
    a = np.array([[COLORS[c] for c in r] for r in rows], dtype=np.uint8)
    Image.fromarray(a, 'RGBA').save(path)


def frame_text(rows=LABELS, tail=''):
    return 'labels = """\n' + '\n'.join(rows) + '\n"""\n' + tail


@pytest.fixture
def project_dir(tmp_path):
    """A project with two identical frames, ingested and labelled."""
    from duckart.project import ingest, load_project

    (tmp_path / 'dump').mkdir()
    for name in ('01_5_8', '02_5_8'):
        figure_png(tmp_path / 'dump' / f'{name}.png')
    (tmp_path / 'project.toml').write_text(PROJECT)
    (tmp_path / 'recipe.toml').write_text(RECIPE)
    ingest(load_project(tmp_path))
    (tmp_path / 'frames').mkdir()
    for fid in ('01', '02'):
        (tmp_path / 'frames' / f'{fid}.toml').write_text(frame_text())
    return tmp_path
