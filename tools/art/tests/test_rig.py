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
points = { foot = [5, 11] }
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
'''.replace(
    'order = "HC"', ''
)

POSE = '''
[landmarks]
foot = [5.5, 11.5]
[[place]]
part = "body"
at = [14, 16]
[[place]]
part = "head"
at = [14, 16]
'''


@pytest.fixture
def rig_dir(project_dir):
    (project_dir / 'recipe.toml').write_text(RECIPE.replace('order = "HC"', 'order = "dHC"') + PARTS)
    (project_dir / 'project.toml').write_text(
        PROJECT.replace('frames = ["01_5_8", "02_5_8"]', 'frames = ["01_5_8"]') + '[canvas]\npad = [2, 2, 2, 0]\n'
    )
    (project_dir / 'frames' / '02.toml').unlink()
    (project_dir / 'frames' / '01.toml').write_text(frame_text(tail=POSE))
    return project_dir


def report(rig_dir, pose=None, limits=''):
    if pose is not None:
        (rig_dir / 'frames' / '01.toml').write_text(frame_text(tail=pose))
    if limits:
        (rig_dir / 'project.toml').write_text((rig_dir / 'project.toml').read_text() + limits)
    p = load_project(rig_dir)
    run.render_all(p)
    rep, rendered = run.check_all(p)
    return rep['frames']['01'], rendered['01']


def test_rig_frame_passes_and_grows_the_canvas(rig_dir):
    f, (base, _frame, r) = report(rig_dir)
    assert f['pass'], f['reasons']
    assert r.rgba.shape == (28, 28, 4)  # (12 + 2) * 2 by (10 + 2 + 2) * 2
    assert base.out_name == '01_14_20' and f['file'] == '01_14_20.png'  # the anchor grows with the pad, doubled
    ids = {c['id'] for c in f['checks']}
    assert {'PART_PIXELS_DIFFER', 'PIXEL_FROM_NO_PART', 'RIG_PART_MISSING', 'PART_CROSSES_CANVAS', 'JOINT_GAP',
            'LANDMARK_OFF', 'PAST_CANVAS', 'PROPORTION_OFF', 'CONTRAST_LOW'} <= ids  # fmt: skip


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
    f, _ = report(rig_dir, POSE.replace('part = "head"\nat = [14, 16]', 'part = "head"\nat = [14, 8]'))
    assert 'JOINT_GAP' in f['reasons']  # the head floats above the body
    f, _ = report(rig_dir, POSE[: POSE.index('[[place]]\npart = "head"')])
    assert f['reasons'] == ['RIG_PART_MISSING']
    f, _ = report(rig_dir, '\n[absent]\nhead = "off screen"\n' + POSE[: POSE.index('[[place]]\npart = "head"')])
    assert f['pass']


def test_landmark_feet_and_canvas_limits(rig_dir):
    f, _ = report(rig_dir, POSE.replace('part = "body"\nat = [14, 16]', 'part = "body"\nat = [20, 16]'))
    assert 'LANDMARK_OFF' in f['reasons']  # the foot is 6 art px from where the game puts it
    f, _ = report(rig_dir, POSE.replace('part = "body"\nat = [14, 16]', 'part = "body"\nat = [14, 14]'))
    assert 'FEET_OFF_LINE' in f['reasons']
    f, _ = report(rig_dir, POSE.replace('part = "head"\nat = [14, 16]', 'part = "head"\nat = [14, 3]'))
    assert 'PART_CROSSES_CANVAS' in f['reasons']  # two head rows are above the grown canvas
    f, _ = report(rig_dir, limits='[limits]\npast_canvas_max = 1\n')
    assert 'PAST_CANVAS' in f['reasons'] and f['checks']  # the art goes 2 px past the dumped canvas on the left


def test_proportion_and_contrast(rig_dir):
    recipe_file = rig_dir / 'recipe.toml'
    text = recipe_file.read_text()
    recipe_file.write_text(text.replace('target = 0.5', 'target = 0.9'))
    f, _ = report(rig_dir)
    assert f['reasons'] == ['PROPORTION_OFF']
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
    assert (rig_dir / 'pack' / 'sprites@2x' / '00' / '01_14_20.png').exists()
    for cmd in (['look'], ['sheet'], ['gif']):
        assert cli.main(root + cmd) == 0
