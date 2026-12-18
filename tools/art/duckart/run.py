"""Orchestration: render frames, run every check, write the report, build the pack."""

import io
import json

import numpy as np
from PIL import Image

from . import checks, labels, paint, rig
from .project import ArtError, scale_tag
from .recipe import load_recipe

EXIT_PASS, EXIT_USAGE, EXIT_FAIL = 0, 2, 3


def png_bytes(rgba):
    """PNG bytes without metadata; transparent pixels are stored as 0,0,0,0."""
    clean = rgba.copy()
    clean[clean[:, :, 3] == 0] = 0
    buf = io.BytesIO()
    Image.fromarray(clean, 'RGBA').save(buf, format='PNG', optimize=False, compress_level=9)
    return buf.getvalue()


def load_png(path):
    return np.array(Image.open(path).convert('RGBA'))


def render_frame(project, recipe, fid):
    """(base on the grown canvas, frame on the grown canvas, render)."""
    raw = project.base(fid, raw=True)
    frame = labels.load_frame(project, fid)
    problems = labels.validate(frame, raw, set(recipe.by_label)) if frame.rows else []
    if problems:
        more = f' (+{len(problems) - 8} more)' if len(problems) > 8 else ''
        raise ArtError(f'frames/{raw.fid}.toml: ' + '; '.join(problems[:8]) + more)
    base = project.base(fid)
    frame = labels.padded(frame, base.pad)
    if frame.places:
        return base, frame, rig.render(frame, recipe, base.art_shape, base.pad_art[:2], base.scale)
    if base.scale != 2:
        raise ArtError(
            f'frames/{raw.fid}.toml: a traced frame (no [[place]]) needs scale 2; at scale {base.scale:g} '
            'build the frame from parts'
        )
    return base, frame, paint.render(frame, recipe)


def render_all(project, fids=None):
    """Render and write out/render/<2x name>.png. Returns {fid: (base, frame, render)}."""
    recipe = load_recipe(project)
    done = {}
    for name in project.frames:
        base = project.base(name)
        if fids and base.fid not in fids:
            continue
        if not project.frame_file(name).exists():
            continue
        base, frame, r = render_frame(project, recipe, name)
        project.out('render', f'{base.out_name}.png').write_bytes(png_bytes(r.rgba))
        done[base.fid] = (base, frame, r)
    return recipe, done


def _anim_pairs(project, have):
    pairs = []
    for name, anim in project.anims().items():
        ids = [f for f in anim['frames']]
        for a, b in zip(ids, ids[1:] + ids[:1] if anim.get('loop', True) else ids[1:]):
            if a != b and a in have and b in have and (b, a, name) not in pairs:
                pairs.append((a, b, name))
    return pairs


def check_all(project, fids=None):
    """Every check on every labelled frame. Returns the report dict."""
    recipe = load_recipe(project)
    limits = project.limits
    rendered = {}
    for name in project.frames:
        if project.frame_file(name).exists():
            base, frame, r = render_frame(project, recipe, name)
            rendered[base.fid] = (base, frame, r)
    report = {'limits': limits, 'frames': {}}
    for fid, (base, frame, r) in rendered.items():
        if fids and fid not in fids:
            continue
        out = checks.picture_checks(r.rgba, base, limits, recipe.palette) + checks.render_checks(
            r, frame, recipe, limits
        )
        if r.rig is not None:
            out += checks.rig_checks(r, frame, base, recipe, limits)
        again = render_frame(project, load_recipe(project), fid)[2]
        same = png_bytes(again.rgba) == png_bytes(r.rgba)
        disk = project.root / 'out' / 'render' / f'{base.out_name}.png'
        fresh = disk.exists() and disk.read_bytes() == png_bytes(r.rgba)
        out.append(
            checks.result(
                'NOT_DETERMINISTIC', same, same, True, 'two renders from the same inputs give the same PNG bytes'
            )
        )
        out.append(
            checks.result(
                'RENDER_STALE', fresh, fresh, True, 'out/render holds the PNG that the current labels and recipe give'
            )
        )
        ref = recipe.rigid_reference
        if r.rig is None and ref and ref in rendered and recipe.rigid_parts:
            out.append(checks.check_rigid(r, rendered[ref][2], recipe, limits, set(frame.absent) | set(frame.flex)))
        for a, b, anim in _anim_pairs(project, rendered):
            if fid in (a, b) and r.rig is None:
                out.append(checks.check_volume(rendered[a], rendered[b], recipe, limits, f'{anim}: {a}-{b}'))
            if fid in (a, b) and r.rig is not None and rendered[a][2].rig and rendered[b][2].rig:
                out.append(checks.check_walk(rendered[a][2], rendered[b][2], recipe, limits, f'{anim}: {a}-{b}'))
        fixed_ref = next((v for v in rendered.values() if v[2].rig is not None), None)
        if r.rig is not None and recipe.rig.get('fixed') and fixed_ref is not None:
            out.append(checks.check_fixed(r, fixed_ref[2], base, fixed_ref[0], recipe))
        if r.rig is not None:
            for anim, spec in project.anims().items():
                seq = [rendered[f][2] for f in spec['frames'] if f in rendered and rendered[f][2].rig]
                if fid in spec['frames'] and len(seq) == len(spec['frames']):
                    out.append(checks.check_bob(seq, recipe, limits, anim))
            every = [x[2] for x in rendered.values() if x[2].rig is not None]
            out.append(checks.check_pad(every, base, limits))
        report['frames'][fid] = {
            'file': f'{base.out_name}.png',
            'pass': all(c['pass'] for c in out),
            'reasons': sorted({c['id'] for c in out if not c['pass']}),
            'patch_pixels': r.patch_px,
            'checks': out,
        }
    report['pass'] = bool(report['frames']) and all(f['pass'] for f in report['frames'].values())
    return report, rendered


def style_of(project, paths):
    """The edge treatment of outside PNGs (a style target), in the recipe's families: see checks.edge_style."""
    recipe = load_recipe(project)
    out = {}
    for path in paths:
        rgba = load_png(path)
        out[str(path)] = {**checks.edge_style(rgba, recipe), 'orphans': int(checks.orphan_mask(rgba).sum())}
    keys = ('ink', 'light', 'colors', 'orphans')
    if out:
        out['range'] = {k: [min(v[k] for v in out.values()), max(v[k] for v in out.values())] for k in keys}
    return out


def check_png(project, fid, path):
    """Picture checks on an outside PNG (an earlier attempt) for the same base."""
    base = project.base(fid, raw=True)
    rgba = load_png(path)
    out = checks.picture_checks(rgba, base, project.limits, None)
    if out[0]['pass']:
        out.append(checks.check_orphans(rgba, project.limits['orphans_max']))
    return {
        'file': str(path),
        'pass': all(c['pass'] for c in out),
        'reasons': sorted({c['id'] for c in out if not c['pass']}),
        'checks': out,
    }


def write_report(project, report):
    path = project.out('check', 'report.json')
    path.write_text(json.dumps(report, indent=1, sort_keys=True) + '\n')
    return path


def summary(report):
    lines = []
    for fid, f in report['frames'].items():
        lines.append(f'{fid} {"pass" if f["pass"] else "FAIL"} {" ".join(f["reasons"])}'.rstrip())
        for c in f['checks']:
            if not c['pass']:
                lines.append(f'   {c["id"]}: {json.dumps(c["value"])} (limit {json.dumps(c["limit"])}) - {c["what"]}')
    return '\n'.join(lines)


def pack(project):
    """Copy only frames that pass every check into pack/. A failed frame's old file is removed."""
    render_all(project)
    report, rendered = check_all(project)
    write_report(project, report)
    cfg = project.cfg.get('pack', {})
    group = cfg.get('group', '00')
    folder = project.root / 'pack' / f'sprites@{scale_tag(project.scale)}' / group
    folder.mkdir(parents=True, exist_ok=True)
    packed, refused = [], []
    for fid, (base, _frame, r) in rendered.items():
        dst = folder / f'{base.out_name}.png'
        if report['frames'][fid]['pass']:
            dst.write_bytes(png_bytes(r.rgba))
            packed.append(dst.name)
        else:
            dst.unlink(missing_ok=True)
            refused.append(f'{dst.name}: {" ".join(report["frames"][fid]["reasons"])}')
    keys = ('id', 'name', 'version', 'author', 'description', 'game', 'prg_sha256')
    lines = [f'{k} = {json.dumps(cfg[k])}' for k in keys if k in cfg]
    (project.root / 'pack' / 'mod.toml').write_text('\n'.join(lines) + '\n')
    return packed, refused
