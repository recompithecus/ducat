"""Project scale 1.5 (3 art pixels per 2 game pixels) and typed edges (a lineless style typed colour by colour)."""

import numpy as np
import pytest
from PIL import Image

from conftest import PROJECT, RECIPE, frame_text
from duckart import checks, cli, look, run, scale
from duckart.project import ArtError, art_len, art_pos, ingest, load_project
from duckart.recipe import parse_recipe

TYPED = '''
[style]
edges = "typed"
ink = "ink"
detail = "n"
[style.letters]
K = "ink"
a = "gold_d"
y = "gold"
w = "pale"
n = "glint"
[style.families]
gold = ["gold_d", "gold"]
pale = ["pale"]
blue = ["glint"]
[palette]
ink = "#101018"
gold_d = "#c07010"
gold = "#ffb000"
pale = "#f0f0ff"
glint = "#2040a0"
[rig]
required = ["body", "wings"]
joints = [["wings", "body"]]
fixed = ["body"]
[parts.body]
pivot = [0, 0]
rows = [
  ".aaaaaaaaaaaaa.",
  "ayyyyyyyyyyyyya",
  "ayyKKyyyyyKKyya",
  "ayyKnyyyyyKKyya",
  "ayyKKyyyyyKKyya",
  "ayyyyyyyyyyyyya",
  "ayyyyyyyyyyyyya",
  "ayyyyyyyyyyyyya",
  "ayyyyyyyyyyyyya",
  "ayyyyyyyyyyyyya",
  "ayyyyyyyyyyyyya",
  ".aaaaaaaaaaaaa.",
]
[parts.wings_up]
pivot = [0, 0]
rows = [
  "wwwwwwwwwwwwwww",
  "wwwwwwwwwwwwwww",
  "wwwwwwwwwwwwwww",
  "wwwwwwwwwwwwwww",
  "wwwwwwwwwwwwwww",
]
[parts.wings_low]
pivot = [0, 0]
rows = [
  "..wwwwwwwwwww..",
  "wwwwwwwwwwwwwww",
  "wwwwwwwwwwwwwww",
  "wwwwwwwwwwwwwww",
  "wwwwwwwwwwwwwww",
]
'''

POSE = '''
[[place]]
part = "{wings}"
name = "wings"
at = [0, 1]
[[place]]
part = "body"
at = [{x}, 6]
'''


def project15(project_dir, recipe=TYPED, poses=('wings_up', 'wings_low'), x=(0, 0), extra=''):
    """The synthetic 10x12 frames at scale 1.5: a 15x18 art canvas, anchor (5, 8) -> (8, 12)."""
    (project_dir / 'project.toml').write_text('scale = 1.5\n' + PROJECT + extra)
    (project_dir / 'recipe.toml').write_text(recipe)
    for fid, wings, dx in zip(('01', '02'), poses, x):
        (project_dir / 'frames' / f'{fid}.toml').write_text(POSE.format(wings=wings, x=dx))
    return load_project(project_dir)


def by_id(report, fid):
    return {c['id']: c for c in report['frames'][fid]['checks']}


def test_lengths_and_positions():
    assert art_len(16, 1.5) == 24 and art_len(10, 1.5) == 15 and art_len(5, 1.5) == 8 and art_len(16, 2) == 32
    assert art_pos(8, 1.5) == 12 and art_pos(12, 2) == 24
    a = np.arange(4).reshape(2, 2)
    assert scale.nearest(a, 1.5).tolist() == [[0, 0, 1], [0, 0, 1], [2, 2, 3]]
    assert (scale.nearest(a, 2) == scale.nearest2x(a)).all()


def test_canvas_anchor_and_pack_folder(project_dir):
    p = project15(project_dir)
    _recipe, done = run.render_all(p)
    base, _frame, r = done['01']
    assert r.rgba.shape[:2] == (18, 15) and base.out_name == '01_8_12'
    packed, refused = run.pack(p)
    assert refused == [] and sorted(packed) == ['01_8_12.png', '02_8_12.png']
    assert (project_dir / 'pack' / 'sprites@1.5x' / '00' / '01_8_12.png').exists()
    assert not (project_dir / 'pack' / 'sprites@2x').exists()


def test_scale_2_is_unchanged(project_dir):
    p = load_project(project_dir)
    assert p.scale == 2 and p.base('01').out_name == '01_10_16' and p.base('01').art_shape == (24, 20)
    run.pack(p)
    assert (project_dir / 'pack' / 'sprites@2x' / '00').is_dir()


def test_scale_and_pad_are_validated(project_dir):
    (project_dir / 'project.toml').write_text('scale = 3\n' + PROJECT)
    with pytest.raises(ArtError, match='scale is one of'):
        load_project(project_dir).scale
    p = project15(project_dir, extra='[canvas]\npad = [0, 1, 0, 0]\n')
    with pytest.raises(ArtError, match='whole art'):
        p.base('01')
    p = project15(project_dir, extra='[canvas]\npad = [0, 2, 0, 0]\n')
    assert p.base('01').pad_art == (0, 3, 0, 0) and p.base('01').out_name == '01_8_15'


def test_traced_frame_is_refused_at_15(project_dir):
    (project_dir / 'project.toml').write_text('scale = 1.5\n' + PROJECT)
    with pytest.raises(ArtError, match='needs scale 2'):
        run.render_all(load_project(project_dir))


def test_typed_edges_add_no_pixel(project_dir):
    p = project15(project_dir)
    recipe, done = run.render_all(p)
    r = done['01'][2]
    want = {'K': '#101018', 'a': '#c07010', 'y': '#ffb000', 'n': '#2040a0'}
    rows = recipe.parts['body']['rows']
    for y, row in enumerate(rows):
        for x, c in enumerate(row):
            px = r.rgba[6 + y, x]
            if c == '.':
                assert px[3] == 0
            else:
                assert '#%02x%02x%02x' % tuple(int(v) for v in px[:3]) == want[c]
    assert (r.role != 3).all()  # no outline pixel was drawn


def test_typed_checks_and_fixed_body(project_dir):
    p = project15(project_dir)
    run.render_all(p)
    report, _ = run.check_all(p)
    c = by_id(report, '02')
    assert report['pass'], run.summary(report)
    assert 'OUTLINE_OPEN' not in c and c['EDGE_INK_SHARE']['value'] == 0.0
    assert c['FAMILY_TONES']['value']['tones'] == {'gold': 2, 'pale': 1, 'blue': 1}
    assert c['FIXED_PART_DIFFERS']['pass'] and c['FIXED_PART_DIFFERS']['value']['share_compared'] == {'body': 1.0}
    assert c['CENTRE_OFF']['value']['offset'] == [0.0, -0.25] and c['FEET_OFF_LINE']['pass']


def test_fixed_body_that_moves_fails(project_dir):
    p = project15(project_dir, x=(0, 1))
    run.render_all(p)
    report, _ = run.check_all(p)
    c = by_id(report, '02')
    assert not c['FIXED_PART_DIFFERS']['pass'] and c['FIXED_PART_DIFFERS']['value']['differ'] == {
        'body': {'moved': [1, 0]}
    }
    assert not c['PART_CROSSES_CANVAS']['pass']


def test_edge_limits_fail_a_frame(project_dir):
    p = project15(project_dir, extra='[limits]\nedge_light_max = 0.1\nedge_ink_min = 0.05\ncentre_tol = 0\n')
    run.render_all(p)
    report, _ = run.check_all(p)
    c = by_id(report, '01')
    assert not c['EDGE_INK_SHARE']['pass'] and c['EDGE_LIGHT_SHARE']['pass']
    p = project15(project_dir, recipe=TYPED.replace('".aaaaaaaaaaaaa.",\n]', '".yyyyyyyyyyyyy.",\n]', 1))
    (project_dir / 'project.toml').write_text('scale = 1.5\n' + PROJECT + '[limits]\nedge_light_max = 0.1\n')
    p = load_project(project_dir)
    run.render_all(p)
    report, _ = run.check_all(p)
    assert not by_id(report, '01')['EDGE_LIGHT_SHARE']['pass']


def test_stray_colour_and_recipe_errors(project_dir):
    stray = TYPED.replace('blue = ["glint"]\n', '')
    p = project15(project_dir, recipe=stray)
    run.render_all(p)
    report, _ = run.check_all(p)
    assert by_id(report, '01')['FAMILY_TONES']['value']['stray'] == ['#2040a0']
    with pytest.raises(ArtError, match='typed edges need ink'):
        parse_recipe(TYPED.replace('ink = "ink"\ndetail', 'detail'))
    with pytest.raises(ArtError, match='edges is'):
        parse_recipe(TYPED.replace('"typed"', '"soft"'))
    assert not parse_recipe(RECIPE).typed


def test_style_command_measures_a_png(project_dir, capsys):
    p = project15(project_dir)
    run.render_all(p)
    png = project_dir / 'out' / 'render' / '01_8_12.png'
    assert cli.main(['--project', str(project_dir), 'style', str(png)]) == 0
    out = capsys.readouterr().out
    assert '"ink": 0.0' in out and '"range"' in out and '"gold": 2' in out
    s = run.style_of(p, [png])[str(png)]
    assert s['colors'] == 5 and s['stray'] == [] and s['edge_px'] > 0


def test_looking_tools_at_15(project_dir):
    p = project15(project_dir)
    assert cli.main(['--project', str(project_dir), 'look', '--scale', '8']) == 0
    assert cli.main(['--project', str(project_dir), 'sheet', '--scale', '4']) == 0
    assert cli.main(['--project', str(project_dir), 'gif', '--scale', '4']) == 0
    assert Image.open(project_dir / 'out' / 'look' / '01-big.png').size == (15 * 10 + 22, 18 * 10 + 22)
    with pytest.raises(ArtError, match='even number'):
        look.base_k(3, 1.5)
    assert look.base_k(4, 1.5) == 6 and look.base_k(3, 2) == 6


def test_walk_check_needs_declared_points(project_dir):
    p = project15(project_dir)
    run.render_all(p)
    report, rendered = run.check_all(p)
    recipe = parse_recipe(TYPED)
    c = checks.check_walk(rendered['01'][2], rendered['02'][2], recipe, p.limits, 'walk: 01-02')
    assert c['pass'] and c['value']['moves'] == {}
