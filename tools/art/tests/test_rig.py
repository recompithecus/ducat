"""The cut-out rig: frames built from library parts, and the checks that guard them."""

import numpy as np
import pytest

from conftest import PROJECT, RECIPE, frame_text
from duckart import checks, cli, rig, run
from duckart.project import ArtError, load_project
from duckart.recipe import load_recipe

PARTS = '''
[materials.spot]
labels = "d"
ramp = ["dot"]
outline = "ink"
line = ""
edge = false
detail = true
[rig]
line = "ink"
required = ["body", "head"]
joints = [["head", "body"]]
[rig.match]
"body.foot" = { nes = "foot" }
[rig.proportions]
head_to_body = { of = ["head"], to = ["body"], target = 0.5 }
[rig.features]
spot = "d"
[parts.body]
pivot = [5, 0]
points = { foot = [5, 11], neck = [5, 0] }
rows = [
  "..CCCCCCCC..",
  ".CCCCCCCCCC.",
  "CCCCCCCCCCCC",
  "CCCCCCCCCCCC",
  "CCCCCdCCCCCC",
  "CCCCCCCCCCCC",
  "CCCCCCCCCCCC",
  "CCCCCCCCCCCC",
  "CCCCCCCCCCCC",
  "CCCCCCCCCCCC",
  ".CCCCCCCCCC.",
  "..CCCCCCCC..",
]
[parts.head]
pivot = [3, 5]
points = { top = [3, 0] }
rows = [
  "..HHHH..",
  ".HHHHHH.",
  "HHHHHHHH",
  "HHHHHHHH",
  ".HHHHHH.",
  "..HHHH..",
]
[parts.head.variants.tall]
at = [0, 0]
rows = ["HH"]
[parts.head.variants.flat]
replace = true
pivot = [2, 1]
points = { top = [2, 0] }
rows = [
  "HHHHH",
  "HHHHH",
]
'''.replace(
    'order = "HC"', ''
)

POSE = '''
[landmarks]
foot = [5.5, 11.5]
[[place]]
part = "body"
at = [10, 12]
[[place]]
part = "head"
on = "body.neck"
'''


@pytest.fixture
def rig_dir(project_dir):
    (project_dir / 'recipe.toml').write_text(RECIPE.replace('order = "HC"', 'order = "dHC"') + PARTS)
    (project_dir / 'project.toml').write_text(
        PROJECT.replace('frames = ["01_5_8", "02_5_8"]', 'frames = ["01_5_8"]')
        + '[limits]\nfill_h_min = 0.6\nfill_w_min = 0.5\n'
    )
    (project_dir / 'frames' / '02.toml').unlink()
    (project_dir / 'frames' / '01.toml').write_text(frame_text(tail=POSE))
    return project_dir


def report(rig_dir, pose=None, limits='', pad=None):
    if pose is not None:
        (rig_dir / 'frames' / '01.toml').write_text(frame_text(tail=pose))
    text = (rig_dir / 'project.toml').read_text()
    if limits:
        text = text.replace('[limits]\n', '[limits]\n' + limits)
    if pad:
        text += f'[canvas]\npad = {pad}\n'
    (rig_dir / 'project.toml').write_text(text)
    p = load_project(rig_dir)
    run.render_all(p)
    rep, rendered = run.check_all(p)
    return rep['frames']['01'], rendered['01']


def test_rig_frame_passes_every_check(rig_dir):
    f, (base, _frame, r) = report(rig_dir)
    assert f['pass'], f['reasons']
    assert r.rgba.shape == (24, 20, 4) and base.out_name == '01_10_16'
    ids = {c['id'] for c in f['checks']}
    assert {'PART_PIXELS_DIFFER', 'PIXEL_FROM_NO_PART', 'RIG_PART_MISSING', 'PART_CROSSES_CANVAS', 'JOINT_GAP',
            'LANDMARK_OFF', 'PAST_CANVAS', 'PROPORTION_OFF', 'CONTRAST_LOW', 'FIGURE_FILL', 'TOO_MANY_VARIANTS',
            'CANVAS_PAD_LOOSE'} <= ids  # fmt: skip


def test_pad_grows_canvas_and_anchor_and_must_be_used(rig_dir):
    f, (base, _frame, r) = report(rig_dir, pad=[0, 2, 0, 0])
    assert r.rgba.shape == (28, 20, 4) and base.out_name == '01_10_20'  # anchor y (8 + 2) doubled
    assert f['reasons'] == ['CANVAS_PAD_LOOSE']  # nothing goes past the dumped canvas: the pad is not needed
    up = POSE.replace('at = [10, 12]', 'at = [10, 2]')  # the whole figure 10 px up: the head is 3 px past the top
    f, _ = report(rig_dir, up, 'past_canvas_max = 1\n')
    assert 'CANVAS_PAD_LOOSE' not in f['reasons'] and 'PAST_CANVAS' in f['reasons'] and 'FEET_OFF_LINE' in f['reasons']


def test_parts_hang_on_each_other(rig_dir):
    _f, (_b, _fr, a) = report(rig_dir)
    _f, (_b, _fr, b) = report(rig_dir, POSE.replace('at = [10, 12]', 'at = [12, 12]'))
    assert b.landmarks['head.top'][0] - a.landmarks['head.top'][0] == 2  # the head followed the body
    (rig_dir / 'frames' / '01.toml').write_text(frame_text(tail=POSE.replace('on = "body.neck"', 'on = "body.nose"')))
    p = load_project(rig_dir)
    with pytest.raises(ArtError, match="'body.nose' is not known"):
        run.render_frame(p, load_recipe(p), '01')


def test_replace_variant_is_its_own_drawing(rig_dir):
    recipe = load_recipe(load_project(rig_dir))
    grid, pivot, points = rig.part_spec(recipe, 'head', 'flat', 't')
    assert grid.shape == (2, 5) and pivot == (2, 1) and points['top'] == (2, 0)
    f, _ = report(rig_dir, limits='variants_max = 1\n')
    assert f['reasons'] == ['TOO_MANY_VARIANTS']


def test_figure_must_fill_its_container(rig_dir):
    f, _ = report(rig_dir, limits='fill_h_max = 0.65\n')
    assert f['reasons'] == ['FIGURE_FILL']
    out = {c['id']: c for c in f['checks']}['FIGURE_FILL']['value']
    assert out == {'height': 0.708, 'width': 0.6}  # 17 of 24 rows, 12 of 20 columns


def test_walk_must_move_and_bob():
    class R:
        def __init__(self, marks):
            self.landmarks = marks

    class Recipe:
        rig = {'motion': {'points': ['foot.contact'], 'bob': 'torso.pivot'}}

    limits = {'walk_move_min': 4, 'bob_min': 1, 'bob_max': 3}
    a, b = R({'foot.contact': (10, 60), 'torso.pivot': (20, 30)}), R(
        {'foot.contact': (12, 60), 'torso.pivot': (20, 30)}
    )
    assert not checks.check_walk(a, b, Recipe, limits, 'walk: a-b')['pass']  # the foot moved 2 px: a frozen walk
    c = R({'foot.contact': (20, 60), 'torso.pivot': (20, 28)})
    assert checks.check_walk(a, c, Recipe, limits, 'walk: a-c')['pass']
    assert not checks.check_bob([a, b], Recipe, limits, 'walk')['pass']  # the body never rises
    assert checks.check_bob([a, c], Recipe, limits, 'walk')['value']['travel'] == 2
    assert not checks.check_bob([a, R({'torso.pivot': (20, 20)})], Recipe, limits, 'walk')['pass']  # 10 px is a hop


def test_transform_moves_points_with_cells():
    codes = np.array([[1, 2, 3], [4, 5, 6]])
    flipped, pts = rig.transform(codes, {'p': (0, 1)}, True, 0)
    assert flipped.tolist() == [[3, 2, 1], [6, 5, 4]] and pts['p'] == (2, 1)
    turned, pts = rig.transform(codes, {'p': (0, 1)}, False, 1)  # clockwise: what pointed down points left
    assert turned.tolist() == [[4, 1], [5, 2], [6, 3]] and pts['p'] == (0, 0)
    assert turned[pts['p'][1], pts['p'][0]] == codes[1, 0]


def test_soft_rotation_and_unknown_parts_are_refused(rig_dir):
    for bad, message in ((POSE.replace('part = "head"', 'part = "head"\nrot = 45'), 'never rotated softly'),
                         (POSE.replace('part = "head"', 'part = "hat"'), "part 'hat' is not in the recipe"),
                         (POSE + '[[place]]\npart = "head"\nat = [3, 3]\n', 'two placements are named')):  # fmt: skip
        (rig_dir / 'frames' / '01.toml').write_text(frame_text(tail=bad))
        p = load_project(rig_dir)
        with pytest.raises(ArtError, match=message):
            run.render_frame(p, load_recipe(p), '01')


def test_part_pixels_are_the_part_painted_alone(rig_dir):
    p = load_project(rig_dir)
    recipe = load_recipe(p)
    _base, _frame, r = run.render_frame(p, recipe, '01')
    assert all(c['pass'] for c in checks.check_part_pixels(r))
    ys, xs = np.nonzero(r.rig.instances[0].visible & ~r.rig.touched)
    r.rgba[ys[0], xs[0], :3] = (1, 2, 3)  # one pixel of the body is not the body's pixel any more
    out = {c['id']: c for c in checks.check_part_pixels(r)}
    assert out['PART_PIXELS_DIFFER']['value']['differ'] == {'body': 1}
    r.rgba[0, 0] = (16, 16, 24, 255)  # a pixel that comes from no part and no patch
    assert not {c['id']: c for c in checks.check_part_pixels(r)}['PIXEL_FROM_NO_PART']['pass']


def test_variant_changes_only_its_cells(rig_dir):
    recipe = load_recipe(load_project(rig_dir))
    plain, tall = rig.part_grid(recipe, 'head', '', 't'), rig.part_grid(recipe, 'head', 'tall', 't')
    assert int((plain != tall).sum()) == 2 and (plain[1:] == tall[1:]).all()


def test_joint_gap_and_missing_part(rig_dir):
    f, _ = report(rig_dir, POSE.replace('on = "body.neck"', 'at = [10, 4]'))
    assert 'JOINT_GAP' in f['reasons']  # the head floats above the body
    f, _ = report(rig_dir, POSE[: POSE.index('[[place]]\npart = "head"')])
    assert 'RIG_PART_MISSING' in f['reasons']
    f, _ = report(rig_dir, '\n[absent]\nhead = "off screen"\n' + POSE[: POSE.index('[[place]]\npart = "head"')])
    assert 'RIG_PART_MISSING' not in f['reasons']


def test_landmark_feet_and_canvas_limits(rig_dir):
    f, _ = report(rig_dir, POSE.replace('at = [10, 12]', 'at = [4, 12]'))
    assert 'LANDMARK_OFF' in f['reasons']  # the foot is 7 art px from where the game puts it
    f, _ = report(rig_dir, POSE.replace('at = [10, 12]', 'at = [10, 10]'))
    assert 'FEET_OFF_LINE' in f['reasons']
    f, _ = report(rig_dir, POSE.replace('at = [10, 12]', 'at = [10, 2]'))
    assert 'PART_CROSSES_CANVAS' in f['reasons']  # the head is above the canvas and there is no pad


def test_proportion_and_contrast(rig_dir):
    recipe_file = rig_dir / 'recipe.toml'
    text = recipe_file.read_text()
    recipe_file.write_text(text.replace('target = 0.5', 'target = 0.9'))
    f, _ = report(rig_dir)
    assert f['reasons'] == ['PROPORTION_OFF']
    wide = 'head_w = { of = ["head"], to = "figure", axis = "w", target = 0.3, frames = ["01"] }\n[rig.features]'
    recipe_file.write_text(text.replace('[rig.features]', wide))
    f, _ = report(rig_dir)
    assert {c['id']: c for c in f['checks']}['PROPORTION_OFF']['value']['off']['head_w']['ratio'] == 0.667  # 8 of 12
    recipe_file.write_text(text.replace('[rig.features]', wide.replace('"01"', '"zz"')))
    assert report(rig_dir)[0]['pass']  # the proportion is for another frame
    recipe_file.write_text(
        text.replace('line = "ink"\nrequired', 'line = "h1"\nrequired').replace('h0 = "#808080"', 'h0 = "#bbbbbb"')
    )
    f, _ = report(rig_dir)
    assert 'CONTRAST_LOW' in f['reasons']  # a grey head on a grey line: the two parts do not read apart


def test_detail_pixel_survives_and_is_not_an_orphan(rig_dir):
    f, (_base, _frame, r) = report(rig_dir)
    dot = r.labels == ord('d')
    assert int(dot.sum()) == 1 and tuple(int(v) for v in r.rgba[dot][0][:3]) == (255, 208, 64)
    assert 'ORPHAN_PIXELS' not in f['reasons']


def test_parts_sheet_and_pack(rig_dir, capsys):
    root = ['--project', str(rig_dir)]
    assert cli.main(root + ['parts']) == 0
    assert (rig_dir / 'parts.png').exists() and (rig_dir / 'head.png').exists()
    assert cli.main(root + ['pack']) == 0
    assert (rig_dir / 'pack' / 'sprites@2x' / '00' / '01_10_16.png').exists()
    for cmd in (['look'], ['sheet'], ['gif'], ['measure']):
        assert cli.main(root + cmd) == 0
