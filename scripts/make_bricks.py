#!/usr/bin/env python3
"""Bake site/bricks.webp, the seamless wall behind the website. Needs Pillow and numpy.

    python scripts/make_bricks.py
"""
from pathlib import Path

import numpy as np
from PIL import Image

OUT = Path(__file__).resolve().parent.parent / "site" / "bricks.webp"
W, H = 1280, 896                     # drawn at 768 x 537 CSS pixels
BW, BH, GAP = 160, 56, 8             # one brick with its mortar, and the mortar
rng = np.random.default_rng(1964)


def noise(cell, octaves=4):
    """Tileable smooth noise, 0..1."""
    total, amp, norm = np.zeros((H, W)), 1.0, 0.0
    for o in range(octaves):
        c = max(2, cell >> o)
        gw, gh = max(1, W // c), max(1, H // c)
        g = rng.random((gh, gw))
        x, y = np.arange(W) * gw / W, np.arange(H) * gh / H
        x0, y0 = x.astype(int), y.astype(int)
        fx, fy = x - x0, y - y0
        fx, fy = fx * fx * (3 - 2 * fx), (fy * fy * (3 - 2 * fy))[:, None]
        x1, y1 = (x0 + 1) % gw, (y0 + 1) % gh
        a = g[y0][:, x0] * (1 - fx) + g[y0][:, x1] * fx
        b = g[y1][:, x0] * (1 - fx) + g[y1][:, x1] * fx
        total += amp * (a * (1 - fy) + b * fy)
        norm += amp
        amp *= .55
    return total / norm


def main():
    yy, xx = np.mgrid[0:H, 0:W].astype(float)
    xx += (noise(20) - .5) * 7
    yy += (noise(24) - .5) * 6
    row = np.floor(yy / BH).astype(int) % (H // BH)
    bx = xx + (row % 2) * BW / 2
    col = np.floor(bx / BW).astype(int) % (W // BW)
    fx, fy = bx % BW, yy % BH
    inset = np.minimum(np.minimum(fx, BW - fx), np.minimum(fy, BH - fy)) - GAP / 2
    face = np.clip(inset / 2.5, 0, 1)[..., None]

    tone = rng.normal(0, 1, (H // BH, W // BW, 1)) * [.030, .020, .017] + rng.normal(0, 1, (H // BH, W // BW, 3)) * .008
    warm = rng.random((H // BH, W // BW, 1))
    burnt = (rng.random((H // BH, W // BW, 1)) > .88) * .6
    base = np.array([.50, .245, .185]) * (1 - warm * .25) + np.array([.10, .065, .05]) * warm
    base = base * (1 - burnt * .5) + tone
    brick = base[row, col]
    grain, coarse = noise(6, 3), noise(64)
    brick = brick * (.70 + .42 * coarse + .34 * (grain - .5))[..., None]
    pits = np.clip((noise(6, 2) - .74) * 9, 0, 1)
    brick *= (1 - .35 * pits)[..., None]
    light = np.where(fy < BH / 2, np.clip(1 - inset / 5, 0, 1) * .16, -np.clip(1 - inset / 7, 0, 1) * .22)
    brick += light[..., None] * .5
    mortar = np.array([.52, .485, .45]) * (.62 + .45 * noise(10) + .2 * (grain - .5))[..., None]
    mortar *= (.78 + .22 * (fy > BH / 2))[..., None]

    img = mortar * (1 - face) + brick * face
    img *= (.82 + .34 * noise(320, 2))[..., None]                 # a hundred years of weather
    soot = np.clip((noise(160, 3) - .56) * 2, 0, .22)[..., None]
    img = img * (1 - soot) + np.array([.10, .085, .08]) * soot
    Image.fromarray((np.clip(img, 0, 1) * 255).astype("uint8")).save(OUT, quality=62, method=6)
    print(f"{OUT}: {OUT.stat().st_size // 1024} KB")


if __name__ == "__main__":
    main()
