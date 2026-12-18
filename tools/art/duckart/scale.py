"""Integer-map scaling: nearest at any scale, and Scale2x/EPX (edge-refining, adds no new values)."""

import numpy as np


def nearest2x(a):
    return np.repeat(np.repeat(a, 2, axis=0), 2, axis=1)


def nearest(a, scale):
    """Nearest-neighbour copy at `scale` art cells per input cell (1.5: cells are 2 and 1 wide in turn)."""
    if scale == 2:
        return nearest2x(a)
    h, w = a.shape[:2]
    ys = np.minimum((np.arange(int(np.ceil(h * scale - 1e-9))) / scale).astype(int), h - 1)
    xs = np.minimum((np.arange(int(np.ceil(w * scale - 1e-9))) / scale).astype(int), w - 1)
    return a[ys][:, xs]


def scale2x(a, bg=0):
    """Scale2x (EPX) on an integer map. Cells outside the map read as `bg`.

    Every output cell is a copy of an input cell, so a label map stays a label map and a
    silhouette can only lose or gain cells on diagonal steps.
    """
    p = np.pad(a, 1, constant_values=bg)
    e = p[1:-1, 1:-1]
    b, h = p[:-2, 1:-1], p[2:, 1:-1]
    d, f = p[1:-1, :-2], p[1:-1, 2:]
    out = nearest2x(e).copy()
    out[0::2, 0::2] = np.where((d == b) & (b != f) & (d != h), d, e)
    out[0::2, 1::2] = np.where((b == f) & (b != d) & (f != h), f, e)
    out[1::2, 0::2] = np.where((d == h) & (d != b) & (h != f), d, e)
    out[1::2, 1::2] = np.where((h == f) & (d != h) & (b != f), f, e)
    return out
