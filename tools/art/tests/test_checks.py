"""Every guardrail must fail on a broken frame and pass on a good one."""

import json

import numpy as np
import pytest

from conftest import LABELS, PROJECT, RECIPE, frame_text
from duckart import checks, cli, run
from duckart.project import load_project
from duckart.recipe import load_recipe


def by_id(results):
    return {c['id']: c for c in results}


def good(project_dir, fid='01'):
    p = load_project(project_dir)
    recipe = load_recipe(p)
    base, frame, r = run.render_frame(p, recipe, fid)
    return p, recipe, base, frame, r


def test_good_frame_passes_everything(project_dir):
    p = load_project(project_dir)
    run.render_all(p)
    report, _ = run.check_all(p)
    assert report['pass'], run.summary(report)
    ids = {c['id'] for c in report['frames']['01']['checks']}
    assert {'CANVAS_NOT_2X', 'FEET_OFF_LINE', 'ALPHA_NOT_BINARY', 'COLOR_OUTSIDE_PALETTE', 'TOO_MANY_COLORS',
            'SILHOUETTE_IOU_LOW', 'SILHOUETTE_OUTSIDE', 'SILHOUETTE_HOLES', 'JAGGIES', 'ORPHAN_PIXELS', 'OUTLINE_OPEN',
            'OUTLINE_THICK', 'BANDING', 'PILLOW_SHADING', 'PART_MISSING', 'STAMP_MISSING', 'TOO_MANY_PATCH_PIXELS',
            'NOT_DETERMINISTIC', 'RENDER_STALE', 'RIGID_PART_DRIFT', 'VOLUME_DRIFT'} <= ids  # fmt: skip


def test_canvas_feet_alpha(project_dir):
    p, _recipe, base, _frame, r = good(project_dir)
    assert not checks.check_canvas(r.rgba[:, :-2], base)['pass']
    lifted = np.zeros_like(r.rgba)
    lifted[:-2] = r.rgba[2:]
    assert checks.check_feet(lifted, base)['value'] == -2 and not checks.check_feet(lifted, base)['pass']
    soft = r.rgba.copy()
    soft[5, 5, 3] = 128
    assert not checks.check_alpha(soft)['pass']
    assert checks.check_feet(r.rgba, base)['pass'] and checks.check_alpha(r.rgba)['pass']


def test_palette_and_colour_count(project_dir):
    _p, recipe, _base, _frame, r = good(project_dir)
    stray = r.rgba.copy()
    stray[10, 10] = (1, 2, 3, 255)
    out = by_id(checks.check_palette(stray, recipe.palette, 32))
    assert out['COLOR_OUTSIDE_PALETTE']['value'] == ['#010203']
    assert not by_id(checks.check_palette(r.rgba, recipe.palette, 3))['TOO_MANY_COLORS']['pass']
    assert all(c['pass'] for c in checks.check_palette(r.rgba, recipe.palette, 32))


def test_silhouette_catches_wide_frames_and_holes(project_dir):
    p, _recipe, base, _frame, r = good(project_dir)
    wide = r.rgba.copy()
    wide[14:18, 0:3] = (16, 16, 24, 255)  # three pixels left of the body
    out = by_id(checks.check_silhouette(wide, base, p.limits))
    assert not out['SILHOUETTE_OUTSIDE']['pass'] and out['SILHOUETTE_OUTSIDE']['value'] > 0
    holed = r.rgba.copy()
    holed[14:20, 6:14] = 0
    out = by_id(checks.check_silhouette(holed, base, p.limits))
    assert not out['SILHOUETTE_HOLES']['pass'] and not out['SILHOUETTE_IOU_LOW']['pass']
    assert all(c['pass'] for c in checks.check_silhouette(r.rgba, base, p.limits))


def test_orphans(project_dir):
    _p, _recipe, _base, _frame, r = good(project_dir)
    speck = r.rgba.copy()
    speck[16, 6] = (255, 0, 255, 255)
    assert checks.check_orphans(speck, 0)['value']['at'] == [[6, 16]]
    exempt = np.zeros(speck.shape[:2], dtype=bool)
    exempt[16, 6] = True
    assert checks.check_orphans(speck, 0, exempt)['pass']


def test_jaggies_counts_zigzag_runs_only():
    clean = np.zeros((12, 20), dtype=bool)
    for y, x in enumerate([0, 0, 0, 0, 1, 1, 1, 2, 2, 3, 4, 5]):  # runs 4, 3, 2, 1, 1, 1
        clean[y, x:] = True
    assert checks.jaggy_count(clean) == 0
    zigzag = np.zeros((12, 20), dtype=bool)
    for y, x in enumerate([0, 0, 0, 1, 2, 2, 2, 3, 4, 4, 4, 5]):  # runs 3, 1, 3, 1, 3
        zigzag[y, x:] = True
    assert checks.jaggy_count(zigzag) >= 1
    corner = np.zeros((12, 20), dtype=bool)
    for y, x in enumerate([0, 0, 0, 0, 0, 1, 2, 2, 2, 2, 2, 2]):  # one cut corner
        corner[y, x:] = True
    assert checks.jaggy_count(corner) == 0


def test_outline_open_and_thick(project_dir):
    p, recipe, _base, _frame, r = good(project_dir)
    assert all(c['pass'] for c in checks.check_outline(r, recipe, p.limits))
    ys, xs = np.nonzero(r.role == 3)
    y, x = next((y, x) for y, x in zip(ys, xs) if 12 < y < 20 and x < 4)
    r.rgba[y, x] = (*recipe.rgb('c1'), 255)  # a gap in the outline
    assert not by_id(checks.check_outline(r, recipe, p.limits))['OUTLINE_OPEN']['pass']
    _p, _recipe, _base, _frame, r = good(project_dir)
    r.rgba[14:18, 3:5, :3] = recipe.rgb('ink')  # the outline two pixels thick
    assert not by_id(checks.check_outline(r, recipe, p.limits))['OUTLINE_THICK']['pass']


def test_banding_and_pillow(project_dir):
    p, recipe, _base, _frame, r = good(project_dir)
    assert all(c['pass'] for c in checks.check_shading(r, recipe, p.limits))
    r.tone[14, 6:14], r.tone[15, 6:14], r.tone[16, 6:14] = 0, 1, 2  # a 1-pixel band between dark and light
    assert not by_id(checks.check_shading(r, recipe, p.limits))['BANDING']['pass']
    _p, _recipe, _base, _frame, r = good(project_dir)
    coat = (r.labels == ord('C')) & (r.tone >= 0)
    r.tone[coat] = 1  # flat: nothing faces the light
    out = by_id(checks.check_shading(r, recipe, {**p.limits, 'pillow_form_px': 20}))
    assert not out['PILLOW_SHADING']['pass']


def test_required_part_and_stamp(project_dir):
    p, recipe, _base, frame, r = good(project_dir)
    assert all(c['pass'] for c in checks.check_parts(r, frame, recipe, p.limits))
    for x, y, _c in r.stamps['button']:
        r.rgba[y, x] = (*recipe.rgb('c1'), 255)  # something painted over the stamp
    assert by_id(checks.check_parts(r, frame, recipe, p.limits))['STAMP_MISSING']['value'] == {'button': 0.0}
    rows = [row.replace('H', 'C') for row in LABELS]
    (project_dir / 'frames' / '01.toml').write_text(frame_text(rows))
    _p, recipe, _base, frame, r = good(project_dir)
    assert by_id(checks.check_parts(r, frame, recipe, p.limits))['PART_MISSING']['value'] == ['H']
    (project_dir / 'frames' / '01.toml').write_text(frame_text(rows, '\n[absent]\nH = "the head is off screen"\n'))
    _p, recipe, _base, frame, r = good(project_dir)
    assert by_id(checks.check_parts(r, frame, recipe, p.limits))['PART_MISSING']['pass']


def test_patch_budget(project_dir):
    tail = '\n[[patch]]\nat = [8, 14]\nrows = ["kkk", "kkk"]\nwhy = "test"\n'
    (project_dir / 'frames' / '01.toml').write_text(frame_text(tail=tail))
    p, _recipe, _base, _frame, r = good(project_dir)
    assert r.patch_px == 6
    assert not checks.check_patches(r, {**p.limits, 'patch_px_max': 5})['pass']
    assert checks.check_patches(r, p.limits)['pass']


def test_rigid_and_volume_drift(project_dir):
    rows = list(LABELS)
    rows[5] = '...CCCC...'  # the head loses a row to the coat in frame 02
    rows[4] = '..CCCCCC..'
    (project_dir / 'frames' / '02.toml').write_text(frame_text(rows))
    p = load_project(project_dir)
    run.render_all(p)
    report, _ = run.check_all(p)
    assert report['frames']['02']['reasons'] == ['RIGID_PART_DRIFT']
    (project_dir / 'project.toml').write_text(PROJECT + '[limits]\nvolume_area_tol = 0.05\n')
    report, _ = run.check_all(load_project(project_dir))
    assert 'VOLUME_DRIFT' in report['frames']['01']['reasons']
    (project_dir / 'frames' / '02.toml').write_text(frame_text(rows, '\n[flex]\nH = "squashed"\n'))
    (project_dir / 'project.toml').write_text(PROJECT)
    report, _ = run.check_all(load_project(project_dir))
    assert report['frames']['02']['pass']


def test_stale_render_is_caught(project_dir):
    p = load_project(project_dir)
    run.render_all(p)
    (project_dir / 'recipe.toml').write_text(RECIPE.replace('c1 = "#2040c0"', 'c1 = "#208040"'))
    report, _ = run.check_all(load_project(project_dir))
    assert report['frames']['01']['reasons'] == ['RENDER_STALE']


def test_pack_takes_only_passing_frames(project_dir):
    p = load_project(project_dir)
    run.render_all(p)
    packed, refused = run.pack(p)
    folder = project_dir / 'pack' / 'sprites@2x' / '00'
    assert sorted(packed) == ['01_10_16.png', '02_10_16.png'] and not refused
    assert (project_dir / 'pack' / 'mod.toml').read_text().startswith('id = "test"')
    tail = '\n[[patch]]\nat = [6, 14]\nrows = ["kkkkkk", "kkkkkk", "kkkkkk", "kkkkkk", "kkkkkk"]\nwhy = "test"\n'
    (project_dir / 'frames' / '02.toml').write_text(frame_text(tail=tail))
    run.render_all(load_project(project_dir))
    packed, refused = run.pack(load_project(project_dir))
    assert packed == ['01_10_16.png'] and 'TOO_MANY_PATCH_PIXELS' in refused[0]
    assert not (folder / '02_10_16.png').exists()  # the old passing file is gone too


def test_cli_end_to_end(project_dir, capsys):
    root = ['--project', str(project_dir)]
    (project_dir / 'frames' / '02.toml').unlink()
    assert cli.main(root + ['ingest']) == 0
    assert cli.main(root + ['label-seed', '02', '--like', '01']) == 0
    assert cli.main(root + ['render']) == 0
    capsys.readouterr()
    assert cli.main(root + ['check']) == 0
    out = json.loads(capsys.readouterr().out)
    assert out['pass'] and (project_dir / 'out' / 'check' / 'report.json').exists()
    for cmd in (['look'], ['sheet'], ['gif'], ['pack'], ['show', '01']):
        assert cli.main(root + cmd) == 0
    assert (project_dir / 'sheet.png').exists() and (project_dir / 'out' / 'gif' / 'walk-harness.gif').exists()
    assert cli.main(root + ['check', '01', '--png', str(project_dir / 'base' / '01_5_8.png')]) == 3  # a 1x picture
    assert cli.main(root + ['render', 'zz']) == 0
    assert cli.main(root + ['label-seed', '09']) == 2  # not a frame of the project
