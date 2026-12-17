"""Scaling, labels, seeding and the painter."""

import numpy as np
import pytest

from conftest import FIGURE, LABELS, RECIPE, figure_png, frame_text
from duckart import labels, paint, run, scale
from duckart.project import ArtError, load_project
from duckart.recipe import load_recipe, parse_recipe


def test_scale2x_smooths_a_diagonal_and_adds_no_value():
    a = np.array([[1, 0, 0], [1, 1, 0], [1, 1, 1]], dtype=np.int32)
    out = scale.scale2x(a, 0)
    near = scale.nearest2x(a)
    assert out.shape == (6, 6)
    assert set(np.unique(out)) <= {0, 1}
    assert near[1, 2] == 0 and out[1, 2] == 1  # the inner corner of the stair is filled
    assert near[2, 3] == 1 and out[2, 3] == 0  # the outer corner of the stair is cut


def test_scale2x_changes_only_the_corners_of_a_block():
    a = np.zeros((5, 5), dtype=np.int32)
    a[1:4, 1:4] = 7
    changed = scale.scale2x(a, 0) != scale.nearest2x(a)
    assert [(int(y), int(x)) for y, x in zip(*np.nonzero(changed))] == [(2, 2), (2, 7), (7, 2), (7, 7)]


def test_validate_reports_cover_and_letters(project_dir):
    p = load_project(project_dir)
    base = p.base('01')
    rows = list(LABELS)
    rows[1] = '...HHH....'  # one base pixel without a label
    rows[6] = '.xCCCCCCC.'  # a label on a transparent pixel, and an unknown letter
    problems = labels.validate(labels.parse_frame('01', frame_text(rows)), base, {'H', 'C'})
    assert any('row 1 col 6: base pixel has no label' in s for s in problems)
    assert any("row 6 col 1: label 'x' on a transparent" in s for s in problems)
    assert labels.validate(labels.parse_frame('01', frame_text()), base, {'H', 'C'}) == []


def test_render_refuses_bad_labels(project_dir):
    rows = list(LABELS)
    rows[2] = '..HHH?HH..'
    (project_dir / 'frames' / '01.toml').write_text(frame_text(rows))
    p = load_project(project_dir)
    with pytest.raises(ArtError, match="still '\\?'"):
        run.render_frame(p, load_recipe(p), '01')


def test_set_row_rewrites_one_row_only(project_dir):
    f = project_dir / 'frames' / '01.toml'
    f.write_text(frame_text(tail='\n[landmarks]\nchest = [5, 8]\n'))
    labels.set_row(f, 1, '...CCCC...')
    frame = labels.parse_frame('01', f.read_text())
    assert frame.rows[1] == '...CCCC...' and frame.rows[2] == LABELS[2]
    assert frame.landmarks == {'chest': [5, 8]}
    with pytest.raises(ArtError, match='10 letters wide'):
        labels.set_row(f, 1, '...CCCC')


def test_seed_uses_rules_then_nearest_neighbour(project_dir):
    p = load_project(project_dir)
    rows, stats = labels.seed(p.base('01'), load_recipe(p).seed_rules)
    assert rows[3] == '..HHHHHH..'  # white by rule, black by the y rule
    assert rows[8] == '.CCCCCCCC.'  # black outline took its neighbour's label
    assert stats['spread'] > 0 and '?' not in ''.join(rows)


def test_seed_like_copies_corrected_labels(project_dir):
    p = load_project(project_dir)
    shifted = ['..........'] + FIGURE[:-1]
    figure_png(project_dir / 'base' / '02_5_8.png', [r[1:] + '.' for r in shifted])
    corrected = list(LABELS)
    corrected[3] = '..HCCCCH..'  # a correction no rule would make
    like = (p.base('01'), labels.parse_frame('01', frame_text(corrected)))
    rows, stats = labels.seed(p.base('02'), [], like)
    assert stats['shift'] == [1, -1]
    assert rows[4] == '.HCCCCH...'


def test_same_inputs_same_bytes(project_dir):
    p = load_project(project_dir)
    a = run.png_bytes(run.render_frame(p, load_recipe(p), '01')[2].rgba)
    b = run.png_bytes(run.render_frame(p, load_recipe(p), '01')[2].rgba)
    assert a == b


def test_render_is_hard_edged_and_in_palette(project_dir):
    p = load_project(project_dir)
    recipe = load_recipe(p)
    r = run.render_frame(p, recipe, '01')[2]
    assert r.rgba.shape == (24, 20, 4)
    assert set(np.unique(r.rgba[:, :, 3])) == {0, 255}
    used = {tuple(int(v) for v in c) for c in r.rgba[r.rgba[:, :, 3] > 0][:, :3]}
    assert used <= set(recipe.palette.values())
    assert (r.role == paint.ROLE_STAMP).sum() == 4


def test_recipe_change_changes_every_frame(project_dir):
    p = load_project(project_dir)
    before = [run.png_bytes(run.render_frame(p, load_recipe(p), f)[2].rgba) for f in ('01', '02')]
    (project_dir / 'recipe.toml').write_text(RECIPE.replace('c1 = "#2040c0"', 'c1 = "#208040"'))
    after = [run.png_bytes(run.render_frame(p, load_recipe(p), f)[2].rgba) for f in ('01', '02')]
    assert before[0] != after[0] and before[1] != after[1]


def test_light_side_is_lighter(project_dir):
    p = load_project(project_dir)
    r = run.render_frame(p, load_recipe(p), '01')[2]
    coat = (r.labels == ord('C')) & (r.tone >= 0)
    ys, xs = np.nonzero(coat)
    upper_left = coat & (np.add.outer(np.arange(24), np.arange(20)) < (ys.mean() + xs.mean()))
    assert r.tone[upper_left].mean() > r.tone[coat & ~upper_left].mean()


def test_thin_feature_keeps_a_fill_pixel():
    opaque = np.zeros((8, 8), dtype=bool)
    opaque[1:7, 3:5] = True  # a 2-pixel-wide stick
    thin = paint.thin_mask(opaque)
    assert thin[3, 3] and thin[3, 4]
    block = np.zeros((8, 8), dtype=bool)
    block[1:7, 1:7] = True
    assert not paint.thin_mask(block).any()


def test_recipe_errors_name_the_place():
    with pytest.raises(ArtError, match='2 ramp colours need 1 steps'):
        parse_recipe(RECIPE.replace('ramp = ["h0", "h1", "h2"]', 'ramp = ["h0", "h1"]'))
    with pytest.raises(ArtError, match="colour 'nope' is not in"):
        parse_recipe(RECIPE.replace('outline = "ink"\n[materials.coat]', 'outline = "nope"\n[materials.coat]'))
    with pytest.raises(ArtError, match="letter 'q' is not in"):
        parse_recipe(RECIPE.replace('rows = ["gg", "gg"]', 'rows = ["gq"]'))


def test_patch_needs_a_reason():
    with pytest.raises(ArtError, match='needs at, rows and why'):
        labels.parse_frame('01', frame_text(tail='\n[[patch]]\nat = [1, 1]\nrows = ["k"]\n'))
