"""Locate probe dots in a scanout capture and compare them with the display model.

Usage: measure.py STATE.json CAPTURE.png
STATE.json is vrdump output taken in the same session as the capture.
"""
import json
import sys

import numpy as np
from PIL import Image
from scipy import ndimage

from patterns import PROBE_GRID
from vrmodel import Eye

EYES = ("left", "right")


def dots(img):
    """Green-dominant blob centroids (x, y) and their green mass."""
    r, g, b = img[..., 0], img[..., 1], img[..., 2]
    mask = (g > 60) & (g > 2 * r) & (g > 2 * b)
    lab, n = ndimage.label(mask)
    idx = np.arange(1, n + 1)
    mass = np.array(ndimage.sum(g, lab, idx))
    cents = np.array(ndimage.center_of_mass(g, lab, idx))[:, ::-1] + 0.5
    return cents, mass


def grid_of(cents, mass, x0, x1):
    """The 25 heaviest dots in [x0, x1), as rows top->bottom, columns left->right."""
    sel = (cents[:, 0] >= x0) & (cents[:, 0] < x1)
    c = cents[sel][np.argsort(mass[sel])[::-1][:25]]
    c = c[np.argsort(c[:, 1])].reshape(5, 5, 2)
    return np.array([row[np.argsort(row[:, 0])] for row in c])


def main():
    state = json.load(open(sys.argv[1]))
    img = np.asarray(Image.open(sys.argv[2]).convert("RGB")).astype(np.float64)
    H, W, _ = img.shape
    cents, mass = dots(img)
    for k, name in enumerate(EYES):
        e = Eye(state, name)
        ox = k * W / 2
        c = grid_of(cents, mass, ox, ox + W / 2)
        print(f"== {name}: residual px (measured - model, +y = lower on panel)")
        res, fit = [], []
        for i, ay in enumerate(PROBE_GRID[::-1]):
            line = []
            for j, ax in enumerate(PROBE_GRID):
                u, v = e.panel_of_direction(ax, ay)
                dx, dy = c[i, j, 0] - (ox + u * e.width), c[i, j, 1] - v * H
                res.append((dx, dy))
                line.append(f"({dx:+6.2f},{dy:+6.2f})")
                ru, rv = e.sample("g", (c[i, j, 0] - ox) / e.width, c[i, j, 1] / H)
                fit.append((ax, ay, ru, rv))
            print(f"   {ay:+d}: " + " ".join(line))
        res, fit = np.array(res), np.array(fit)
        print(f"   mean ({res[:, 0].mean():+.2f},{res[:, 1].mean():+.2f}) px, rms {np.sqrt((res**2).sum(1).mean()):.2f} px")
        sx, x0 = np.polyfit(fit[:, 2], np.tan(np.radians(fit[:, 0])), 1)
        sy, y0 = np.polyfit(fit[:, 3], np.tan(np.radians(fit[:, 1])), 1)
        print(f"   fitted tan_right: u=0 {x0:+.5f} u=1 {x0 + sx:+.5f}   driver l {e.l:+.5f} r {e.r:+.5f}")
        print(f"   fitted tan_up:    v=0 {y0:+.5f} v=1 {y0 + sy:+.5f}   driver -b {-e.b:+.5f} -t {-e.t:+.5f}")
        ca = np.array(e.ca_null()) * [e.width, H]
        ahead = c[2, 2] - [ox, 0]
        d = ahead - ca
        print(f"   straight-ahead dot ({ahead[0]:.2f},{ahead[1]:.2f}) px")
        print(f"   lens axis (CA null) ({ca[0]:.2f},{ca[1]:.2f}) px, dot offset ({d[0]:+.2f},{d[1]:+.2f})")


if __name__ == "__main__":
    main()
