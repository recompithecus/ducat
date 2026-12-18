"""Command line of the art harness. stdout carries the result (JSON or a path); messages go to stderr."""

import argparse
import json
import sys
from pathlib import Path

from . import labels, look, run
from .project import ArtError, ingest, load_project
from .recipe import load_recipe


def say(*a):
    print(*a, file=sys.stderr)


def cmd_ingest(p, args):
    rows = ingest(p)
    project_out = p.out('ingest.json')
    project_out.write_text(json.dumps(rows, indent=1) + '\n')
    for r in rows:
        base = p.base(r['frame'], raw=True)
        p.out('base-text', f'{base.fid}.txt').write_text(labels.text_view(base) + '\n')
    print(json.dumps(rows))


def cmd_label_seed(p, args):
    recipe = load_recipe(p)
    base = p.base(args.frame, raw=True)
    path = p.frame_file(args.frame)
    if path.exists() and not args.force:
        raise ArtError(f'{path} exists; --force replaces its labels (and drops its patches)')
    like = None
    if args.like:
        like = (p.base(args.like, raw=True), labels.load_frame(p, args.like))
    rows, stats = labels.seed(base, recipe.seed_rules, like)
    labels.write_frame(path, rows)
    say(f'wrote {path}')
    print(json.dumps(stats))


def cmd_show(p, args):
    base = p.base(args.frame, raw=True)
    frame = labels.load_frame(p, args.frame) if p.frame_file(args.frame).exists() else None
    print(labels.text_view(base, frame))


def cmd_set_row(p, args):
    labels.set_row(p.frame_file(args.frame), args.row, args.text)
    print(args.text)


def cmd_render(p, args):
    _recipe, done = run.render_all(p, args.frames)
    print(json.dumps({fid: str(p.out('render', f'{b.out_name}.png')) for fid, (b, _f, _r) in done.items()}))


def cmd_check(p, args):
    if args.png:
        report = run.check_png(p, args.frames[0], Path(args.png))
        print(json.dumps(report, indent=1, sort_keys=True))
        return run.EXIT_PASS if report['pass'] else run.EXIT_FAIL
    report, _ = run.check_all(p, args.frames)
    path = run.write_report(p, report)
    say(run.summary(report))
    say(f'report: {path}')
    print(
        json.dumps(
            {
                'pass': report['pass'],
                'report': str(path),
                'frames': {k: v['reasons'] for k, v in report['frames'].items()},
            }
        )
    )
    return run.EXIT_PASS if report['pass'] else run.EXIT_FAIL


def _refs(p):
    return {k: {**v, 'path': (p.root / v['path']).resolve()} for k, v in p.cfg.get('refs', {}).items()}


def cmd_look(p, args):
    recipe, done = run.render_all(p, args.frames)
    out = {}
    for fid, (base, _frame, r) in done.items():
        path = p.out('look', f'{fid}.png')
        look.look_sheet(r, base, recipe, _refs(p), k=args.scale).save(path)
        out[fid] = str(path)
        look.big_view(r).save(p.out('look', f'{fid}-big.png'))
        out[f'{fid}-big'] = str(p.out('look', f'{fid}-big.png'))
    print(json.dumps(out))


def _column(p, folder, fid):
    """The 2x picture of a frame in another folder (an earlier attempt), whatever its anchor numbers are."""
    found = sorted((p.root / folder).resolve().glob(f'{fid}_*.png'))
    return run.load_png(found[0]) if found else None


def cmd_sheet(p, args):
    _recipe, done = run.render_all(p)
    columns = p.cfg.get('sheet', {}).get('columns', [])
    rows = []
    for name in p.frames:
        base = p.base(name, raw=True)
        cells = [(c['name'], _column(p, c['path'], base.fid)) for c in columns]
        cells.append(
            (p.cfg.get('sheet', {}).get('this', 'harness'), done[base.fid][2].rgba if base.fid in done else None)
        )
        rows.append((base.name, base.rgba, cells))
    path = p.root / 'sheet.png'
    look.compare_sheet(rows, k=args.scale, scale=p.scale).save(path)
    print(path)


def cmd_parts(p, args):
    """parts.png: every library part painted alone at 8x beside the reference crops; head.png: the head."""
    import numpy as np

    from . import paint, rig

    recipe = load_recipe(p)
    painted = []
    for name, spec in recipe.parts.items():
        for variant in [''] + list(spec.get('variants', {})):
            codes = np.pad(rig.part_grid(recipe, name, variant, f'part {name}'), 1)
            rgb, _role, _tone, _forms = paint.paint_labels(codes, recipe, outline=True)
            rgba = np.dstack([rgb, np.where(codes > 0, 255, 0).astype(np.uint8)])
            painted.append((f'{name} {variant}'.strip() + f' {codes.shape[1] - 2}x{codes.shape[0] - 2}', rgba))
    out = {'parts': str(p.root / 'parts.png')}
    look.parts_sheet(painted, _refs(p), k=args.scale).save(p.root / 'parts.png')
    heads = [x for x in painted if x[0].startswith('head')]
    if heads:
        look.parts_sheet(heads, _refs(p), k=args.scale).save(p.root / 'head.png')
        out['head'] = str(p.root / 'head.png')
    print(json.dumps(out))


MEASURES = {  # name: (numerator marks, denominator marks); a size is mark_b - mark_a
    'head_h/figure_h': (('head_top', 'head_bottom'), ('head_top', 'feet_bottom')),
    'torso_h/figure_h': (('torso_top', 'torso_bottom'), ('head_top', 'feet_bottom')),
    'legs_feet_h/figure_h': (('torso_bottom', 'feet_bottom'), ('head_top', 'feet_bottom')),
    'torso_w/head_w': (('torso_left', 'torso_right'), ('head_left', 'head_right')),
    'feet_w/head_w': (('feet_left', 'feet_right'), ('head_left', 'head_right')),
    'foot_w/head_w': (('foot_left', 'foot_right'), ('head_left', 'head_right')),
    'figure_w/figure_h': (('feet_left', 'feet_right'), ('head_top', 'feet_bottom')),
}


def cmd_measure(p, args):
    """Ratios of each reference from the marks typed in project.toml [refs.<name>.marks] (reference pixels)."""
    out = {}
    for name, ref in _refs(p).items():
        marks = ref.get('marks', {})
        look.measure_view(ref['path'], ref.get('crop'), marks).save(p.out('ref', f'{name}.png'))
        ratios = {}
        for key, ((a, b), (c, d)) in MEASURES.items():
            if all(m in marks for m in (a, b, c, d)) and marks[d] != marks[c]:
                ratios[key] = round((marks[b] - marks[a]) / (marks[d] - marks[c]), 3)
        out[name] = ratios
    keys = sorted({k for r in out.values() for k in r})
    out['mean'] = {
        k: round(sum(r[k] for r in out.values() if k in r) / sum(1 for r in out.values() if k in r), 3) for k in keys
    }
    p.out('ref', 'measure.json').write_text(json.dumps(out, indent=1) + '\n')
    print(json.dumps(out))


def cmd_gif(p, args):
    _recipe, done = run.render_all(p)
    out = {}
    for name, anim in p.anims().items():
        if args.anims and name not in args.anims:
            continue
        missing = [f for f in anim['frames'] if f not in done]
        if missing:
            say(f'{name}: frames {missing} are not labelled yet, skipped')
            continue
        # GIF time is in 1/100 s; the game holds each picture for `hold` frames at 60 Hz
        ms = [max(20, round(h * 1000 / 60 / 10) * 10) for h in anim['hold']]
        art = look.gif_frames([(done[f][2].rgba, done[f][0].art_anchor) for f in anim['frames']], args.scale)
        nes = look.gif_frames(
            [(done[f][0].rgba, done[f][0].anchor) for f in anim['frames']], look.base_k(args.scale, p.scale)
        )
        both = [look.side_by_side(a, b) for a, b in zip(nes, art)]
        for kind, frames in (('harness', art), ('nes', nes), ('both', both)):
            path = p.out('gif', f'{name}-{kind}.gif')
            frames[0].save(path, save_all=True, append_images=frames[1:], duration=ms, loop=0, disposal=2)
            out[f'{name}-{kind}'] = str(path)
        look.stack(both, horizontal=True).save(p.out('gif', f'{name}-both-strip.png'))
        strip = look.stack(
            look.gif_frames([(done[f][2].rgba, done[f][0].art_anchor) for f in anim['frames']], args.scale),
            horizontal=True,
        )
        strip.save(p.out('gif', f'{name}-strip.png'))
        out[f'{name}-strip'] = str(p.out('gif', f'{name}-strip.png'))
    print(json.dumps(out))


def cmd_mock(p, args):
    _recipe, done = run.render_all(p)
    cfg = p.cfg.get('room')
    if not cfg:
        raise ArtError('project.toml has no [room]')
    room = look.room((p.root / cfg['tilemap']).read_text(), (p.root / cfg['tiles']).resolve())
    out = {}
    for fid, (base, _frame, r) in done.items():
        if args.frames and fid not in args.frames:
            continue
        at = cfg['at'] if fid not in cfg.get('air', []) else [cfg['at'][0], cfg['at'][1] - cfg.get('air_rise', 24)]
        path = p.out('mock', f'{fid}.png')
        look.room_mock(room, r.rgba, base.art_anchor, at, k=args.scale, scale=p.scale).save(path)
        out[fid] = str(path)
        if args.nes:
            from . import scale as scaling

            path = p.out('mock', f'{fid}-nes.png')
            big = scaling.nearest(base.rgba, p.scale)
            look.room_mock(room, big, base.art_anchor, at, k=args.scale, scale=p.scale).save(path)
            out[f'{fid}-nes'] = str(path)
    print(json.dumps(out))


def cmd_style(p, args):
    """Measure a style target: edge treatment, tones per family, colours, of each PNG named."""
    print(json.dumps(run.style_of(p, [Path(f) for f in args.pngs]), indent=1))


def cmd_pack(p, args):
    packed, refused = run.pack(p)
    for r in refused:
        say(f'refused {r}')
    print(json.dumps({'packed': packed, 'refused': refused}))
    return run.EXIT_PASS if not refused else run.EXIT_FAIL


def build_parser():
    ap = argparse.ArgumentParser(prog='art', description='Label-and-recipe sprite harness, 2x or 1.5x (see SKILL.md).')
    ap.add_argument('--project', required=True, help='project folder with project.toml (not in Git)')
    sub = ap.add_subparsers(dest='cmd', required=True)
    sub.add_parser('ingest', help='copy the dumped 1x frames into base/ and write their text views').set_defaults(
        fn=cmd_ingest
    )
    s = sub.add_parser('label-seed', help='first label guess for one frame from colours and position')
    s.add_argument('frame')
    s.add_argument('--like', help='copy labels from this corrected frame where the 1x pixels are the same')
    s.add_argument('--force', action='store_true')
    s.set_defaults(fn=cmd_label_seed)
    s = sub.add_parser('show', help='text view: base colour letters beside the labels')
    s.add_argument('frame')
    s.set_defaults(fn=cmd_show)
    s = sub.add_parser('set-row', help='replace one label row')
    s.add_argument('frame')
    s.add_argument('row', type=int)
    s.add_argument('text')
    s.set_defaults(fn=cmd_set_row)
    for name, fn, text in (
        ('render', cmd_render, 'paint frames to out/render'),
        ('check', cmd_check, 'run every guardrail; JSON report in out/check/report.json; exit 3 on a failure'),
        ('look', cmd_look, 'per frame: NES, render with grid, parts, diff, tones, references'),
        ('mock', cmd_mock, 'the frame in the dumped room'),
    ):
        s = sub.add_parser(name, help=text)
        s.add_argument('frames', nargs='*')
        s.set_defaults(fn=fn)
        if name in ('look', 'mock'):
            s.add_argument('--scale', type=int, default=8 if name == 'look' else 2)
        if name == 'mock':
            s.add_argument('--nes', action='store_true', help='also the NES frame in the same place')
        if name == 'check':
            s.add_argument('--png', help='run the picture checks on this outside PNG for the one frame named')
    s = sub.add_parser('sheet', help='sheet.png: NES, first try and harness frame at equal scale')
    s.add_argument('--scale', type=int, default=4)
    s.set_defaults(fn=cmd_sheet)
    s = sub.add_parser('gif', help='animation GIFs at the hold lengths in project.toml')
    s.add_argument('anims', nargs='*')
    s.add_argument('--scale', type=int, default=4)
    s.set_defaults(fn=cmd_gif)
    sub.add_parser(
        'measure', help='ratios of the references from the marks in project.toml; ruler pictures in out/ref'
    ).set_defaults(fn=cmd_measure)
    s = sub.add_parser('parts', help='parts.png and head.png: the library parts at 8x beside the reference crops')
    s.add_argument('--scale', type=int, default=8)
    s.set_defaults(fn=cmd_parts)
    sub.add_parser('pack', help='check, then copy only passing frames into pack/').set_defaults(fn=cmd_pack)
    s = sub.add_parser('style', help='edge treatment, tones per family and colours of reference PNGs')
    s.add_argument('pngs', nargs='+')
    s.set_defaults(fn=cmd_style)
    return ap


def main(argv=None):
    args = build_parser().parse_args(argv)
    try:
        code = args.fn(load_project(args.project), args)
    except ArtError as e:
        say(f'art: {e}')
        return run.EXIT_USAGE
    return code or run.EXIT_PASS
