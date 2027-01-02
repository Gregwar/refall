#!/usr/bin/env python3
"""The REFALL logo drawn at any size, for the icons, the README and the videos: the one of the game's menu
(src/menulogo.cpp, the same model), a flat banded blue planet and four pieces of the game going round it, two short pointed
lines of its colour behind each, a gap round what is in front of something else, a darker border to each face of the blocks,
and the word letter-spaced under it. Two looks: "color" (the logo) and "outline" (its white contours only, to lay over a
picture). The icon is the same closer, to fill the square, with fewer and larger pieces the smaller it is.

usage: tools/logo.py OUT.png [--size PX] [--outline]
       tools/logo.py --icon      (all that is kept in the repository: data/icon.png, src/icon.inc, data/refall.ico,
                                  xbox/assets/, and the README's docs/logo.png)
"""
import argparse
import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONT = os.path.join(ROOT, "src", "embed", "JosefinSans-Light.ttf")
ICON_SIZES = (16, 32, 48, 64, 128)
SS = 3  # supersampling
README_INK = (103, 125, 255, 255)  # the README's word: read on GitHub's light and dark pages alike

GLOBE, WAY, REACH = 158.0, 272.0, 325.0  # the planet's radius, the pieces' way round it, all of it (units)
DEEP, PALE = (46, 77, 255), (120, 158, 255)  # the planet's bands
GOLD, PINK, GREEN, VIOLET = (255, 184, 13), (255, 77, 153), (5, 194, 133), (173, 97, 255)
# the pieces: their blocks from their middle, along the way and up
T = ((-1, -0.4), (0, -0.4), (1, -0.4), (0, 0.6))
L = ((-1, -0.4), (0, -0.4), (1, -0.4), (1, 0.6))
O = ((-0.5, -0.5), (0.5, -0.5), (-0.5, 0.5), (0.5, 0.5))
S = ((-1, -0.5), (0, -0.5), (0, 0.5), (1, 0.5))


class Scene:
    """What is drawn: `tilt` turned in the picture, `lean` how much of the way's top is seen (radians), the pieces (blocks,
    colour, place on the way, turned on itself, nodding: radians, 0 .. pi the near half), a block's size, the planet's radius,
    the way's; the pieces' lines: how long (radians), half as wide, half as far from each other; the gap round what is in
    front; the border of a block's faces, in half a block (0: none); all of it as wide as `reach` on both sides."""

    def __init__(self, pieces, cell=37.0, tilt=-0.28, lean=0.34, globe=GLOBE, way=WAY, trail=1.1, width=12.5, apart=17.0, gap=10.0,
                 edge=0.16, reach=REACH, stripes=3):
        self.pieces, self.cell, self.tilt, self.lean, self.globe, self.way = pieces, cell, tilt, lean, globe, way
        self.trail, self.width, self.apart, self.gap, self.edge, self.reach, self.stripes = trail, width, apart, gap, edge, reach, stripes


def menu(t=0.0):
    """The menu's, `t` seconds into its motion."""
    p = []
    for i, (blocks, colour, turn) in enumerate(((T, GOLD, 0), (L, PINK, 2), (O, GREEN, 3), (S, VIOLET, 1))):
        a = t * 0.24 + turn * math.tau / 4 + 0.9
        p.append((blocks, colour, a, a + t * 0.30 + i * 1.3, 0.22 * math.sin(t * 0.45 + i * 2.1)))
    return Scene(p)


def icon_scene(N):
    if N > 80:
        return Scene([(T, GOLD, 1.95, 1.62, 0.05), (S, VIOLET, 0.42, 1.25, 0.0), (L, PINK, 5.58, 1.15, 0.1), (O, GREEN, 3.62, 1.15, 0.0)],
                     cell=45.0, tilt=-0.34, lean=0.46, globe=150.0, way=228.0, trail=1.0, width=13.0, apart=18.0, gap=11.0, edge=0.16, reach=272.0)
    if N > 40:
        return Scene([(T, GOLD, 1.95, 1.62, 0.05), (L, PINK, 5.60, 1.35, 0.1)], cell=58.0, tilt=-0.34, lean=0.46, globe=160.0, way=222.0,
                     trail=1.5, width=17.0, apart=24.0, gap=15.0, edge=0.17, reach=262.0)
    if N > 20:
        return Scene([(T, GOLD, 1.70, 1.60, 0.0)], cell=80.0, tilt=-0.30, lean=0.22, globe=184.0, way=196.0, trail=0.0, gap=20.0, edge=0.0,
                     reach=216.0, stripes=2)
    return Scene([(T, GOLD, 1.571, 1.571, 0.0)], cell=92.0, tilt=0.0, lean=0.14, globe=190.0, way=196.0, trail=0.0, gap=26.0, edge=0.0,
                 reach=206.0, stripes=1)


def _look(scene, W, H, cx, cy, k):
    """What is seen at each point of W x H, the planet's middle at (cx, cy), k pixels to a unit: its colour (0 .. 1, with its
    opacity); which thing (0 none, 1 the planet, 2.. the pieces, 10.. their lines), which part of it, how near, whether it
    is a face's border."""
    ct, st, cl, sl = math.cos(scene.tilt), math.sin(scene.tilt), math.cos(scene.lean), math.sin(scene.lean)
    y, x = np.mgrid[0:H, 0:W].astype(np.float32) + 0.5
    qx, qy = (x - cx) / k, (y - cy) / k
    px, py = qx * ct + qy * st, qy * ct - qx * st
    P, V = np.dstack([px, py * sl, -py * cl]), np.array([0, cl, sl], np.float32)
    rgb, alpha = np.zeros((H, W, 3), np.float32), np.zeros((H, W), np.float32)
    thing, part = np.zeros((H, W), np.int16), np.zeros((H, W), np.int16)
    near, border = np.full((H, W), -1e4, np.float32), np.zeros((H, W), bool)
    G = scene.globe
    on = qx * qx + qy * qy < G * G
    z = np.sqrt(np.maximum(0, G * G - qx * qx - qy * qy))
    lat = 0.13 - (P[..., 2] + V[2] * z) / G  # (its bands go round its own upright)
    band = (np.abs(lat + 0.30) < 0.13) | (np.abs(lat - 0.12) < 0.075) | (np.abs(lat - 0.55) < 0.12)
    if scene.stripes < 3:
        band = (np.abs(lat + 0.30) < 0.17) | ((np.abs(lat - 0.30) < 0.15) & (scene.stripes > 1))
    rgb[on] = np.where(band[..., None], np.float32(PALE), np.float32(DEEP))[on] / 255
    alpha[on], thing[on], near[on] = 1, 1, z[on]
    for i, (blocks, colour, a, turn, nod) in enumerate(scene.pieces):
        at, up = np.array([math.cos(a), math.sin(a), 0]) * scene.way, np.array([0, 0, 1.0])
        along, over = np.array([math.sin(turn), -math.cos(turn), 0]), np.array([math.cos(turn), math.sin(turn), 0])
        M = np.array([along, up * math.cos(nod) + over * math.sin(nod), over * math.cos(nod) - up * math.sin(nod)], np.float32)
        d = M @ V
        d = d + (np.abs(d) < 1e-5) * 1e-5
        for j, (bx, by) in enumerate(blocks):
            r = (P - (at + (M[0] * bx + M[1] * by) * scene.cell).astype(np.float32)) @ M.T
            p, q = (-0.5 * scene.cell - r) / d, (0.5 * scene.cell - r) / d
            hi = np.maximum(p, q)
            n, f, face = np.minimum(p, q).max(-1), hi.min(-1), hi.argmin(-1)
            hit = (n < f) & (f > near)
            rgb[hit], alpha[hit], thing[hit], near[hit] = np.float32(colour) / 255, 1, 2 + i, f[hit]
            part[hit] = (j * 3 + face)[hit]
            # (how far out it is on its face, across and along: the two largest but the face's own)
            out = np.sort(np.abs(r + d * f[..., None]) * 2 / scene.cell, -1)[..., 1]
            border[hit] = (out > 1 - scene.edge)[hit]
    # the pieces' lines, in the way's plane, always under the pieces: pointed, fading over what is behind
    t = -P[..., 2] / V[2]
    ex, ey = P[..., 0], P[..., 1] + V[1] * t
    r, an = np.hypot(ex, ey) - scene.way, np.arctan2(ey, ex)
    free = (t > near) & (thing < 2)
    for i, (_, colour, a, _, _) in enumerate(scene.pieces if scene.trail > 0 else ()):
        q = np.maximum(0, 1 - np.mod(a - an, math.tau) / scene.trail)
        on = free & (q > 0) & (np.abs(np.abs(r) - scene.apart) < scene.width * q ** 0.75)
        o = np.clip(q / 0.72, 0, 1)
        o = (o * o * (3 - 2 * o))[on]
        all_ = o + (1 - o) * alpha[on]
        rgb[on] = (o[:, None] * np.float32(colour) / 255 + ((1 - o) * alpha[on])[:, None] * rgb[on]) / np.maximum(all_, 1e-3)[:, None]
        alpha[on] = all_
        bare = on & (thing == 0)
        thing[bare], near[bare] = 10 + i, t[bare]
    border &= (thing > 1) & (thing < 10)
    return rgb, alpha, thing, part, near, border


def _render(scene, W, H, cx, cy, k):
    """W x H, transparent: what is seen, then the gaps, by the distance to the things around."""
    rgb, alpha, thing, _, near, border = _look(scene, W, H, cx, cy, k)
    cut = np.zeros((H, W), bool)
    R = int(math.ceil(scene.gap * k))
    a = [np.pad(v, R, mode="edge") for v in (thing, near)]
    for dy in range(-R, R + 1):
        for dx in range(-R, R + 1):
            d = math.hypot(dx, dy) / k
            if d == 0 or d > scene.gap:
                continue
            at = (slice(R + dy, R + dy + H), slice(R + dx, R + dx + W))
            B = a[0][at]
            if d < scene.gap - 2 / k and abs(d - 0.6 * scene.gap) > 2 / k:
                continue  # (what is as far as that is seen from the circles round it)
            other = B != thing
            # in front of it (a piece is, of all lines; the planet's gap is thinner)
            front = other & (B > 0) & (B < 10) & ((a[1][at] > near) | ((thing >= 10) & (B > 1)))
            cut |= front & ((B > 1) | (d <= 0.6 * scene.gap)) & (thing > 0)
    rgb = np.where(border[..., None], rgb * np.float32((0.50, 0.40, 0.55)), rgb)
    return Image.fromarray((np.dstack([rgb, np.where(cut, 0, alpha)]) * 255).round().astype(np.uint8), "RGBA")


def _shrink(im, size):
    """Down to its size, its colours weighed by their opacity (no dark edge)."""
    a = np.asarray(im, np.float32)
    a = np.dstack([a[..., :3] * a[..., 3:] / 255, a[..., 3]])
    f = im.width // size[0]
    if im.size == (size[0] * f, size[1] * f):
        a = a.reshape(size[1], f, size[0], f, 4).mean((1, 3))
    rgb = a[..., :3] * 255 / np.maximum(a[..., 3:], 1e-3)
    return Image.fromarray(np.dstack([np.clip(rgb, 0, 255), a[..., 3]]).round().astype(np.uint8), "RGBA")


def _word(im, N, word, ink=(255, 255, 255, 255), base=0.80, ss=SS):
    """The word letter-spaced, centred under the planet (N: the logo's size)."""
    big = Image.new("RGBA", (im.width * ss, im.height * ss), ink[:3] + (0,))
    d = ImageDraw.Draw(big)
    font = ImageFont.truetype(FONT, int(0.095 * N * ss))
    sp = 0.05 * N * ss
    ws = [d.textlength(ch, font=font) for ch in word]
    xx = (im.width * ss - sum(ws) - sp * (len(word) - 1)) / 2
    for ch, w in zip(word, ws):
        d.text((xx, base * N * ss), ch, font=font, fill=ink, anchor="ls")
        xx += w + sp
    im.alpha_composite(_shrink(big, im.size))


def color(N, word="REFALL", t=0.0, ss=SS):
    """The logo, N x N RGBA on a transparent ground (`t`: seconds into its motion)."""
    n = N * ss
    im = _shrink(_render(menu(t), n, n, n / 2, 0.40 * n, 0.42 * n / REACH), (N, N))
    if word:
        _word(im, N, word, ss=ss)
    return im


def outline(N, t=0.0, ss=SS):
    """Its white contours alone (the planet, the pieces and their blocks, the word), as an L image."""
    n = N * ss
    _, _, thing, part, _, _ = _look(menu(t), n, n, n / 2, 0.40 * n, 0.42 * n / REACH)
    what = np.where(thing >= 10, 0, thing.astype(np.int32) * 64 + part)
    edge, w = np.zeros((n, n), bool), max(1, round(0.0032 * n))
    for dy in range(-w, w + 1):
        for dx in range(-w, w + 1):
            if dx * dx + dy * dy <= w * w:
                edge |= np.roll(what, (dy, dx), (0, 1)) != what
    out = Image.new("RGBA", (N, N), (255, 255, 255, 0))
    out.putalpha(Image.fromarray((edge * 255).astype(np.uint8), "L").resize((N, N), Image.BOX))
    _word(out, N, "REFALL", ss=ss)
    return out.getchannel("A")


def icon(N):
    """The icon: the planet and its pieces filling the square."""
    ss = SS if N > 80 else 256 // N
    n = N * ss
    scene = icon_scene(N)
    return _shrink(_render(scene, n, n, 0.5 * n, 0.5 * n, 0.49 * n / scene.reach), (N, N))


def app_icon(N):
    """A phone's icon, to the edges of its square: the planet on the lightest tone of the dark menu's nebula (src/menunebula.cpp:
    blue violet to plum, twice as far from its ground, seen that small), inside the circle Android may cut."""
    g = np.clip(0.5 + 0.42 * ((np.arange(N) + 0.5) / N * 2 - 1), 0, 1)
    g = (g * g * (3 - 2 * g))[None, :, None]
    tint = np.array([0.018, 0.020, 0.050]) * (1 - g) + np.array([0.040, 0.012, 0.036]) * g
    rgb = np.array([0.0196, 0.0157, 0.0510]) + tint * 4.0 * 1.3
    dither = np.random.default_rng(1).random((N, N, 1))  # (no steps along it)
    im = Image.fromarray((rgb * 255 + dither).astype(np.uint8), "RGB").convert("RGBA")
    n = round(N * 0.72)
    im.alpha_composite(icon(n), ((N - n) // 2, (N - n) // 2))
    return im


def readme():
    """The README's: 640 x 440, the word in the planet's blue."""
    ss = SS
    im = _shrink(_render(menu(20.0), 640 * ss, 440 * ss, 320 * ss, 165 * ss, 290 * ss / REACH), (640, 440))
    _word(im, 660, "REFALL", README_INK, 418 / 660)
    return im


def as_arrays(N):
    """For compositing (float32, 0..1): the color logo premultiplied (rgb, alpha) and the outline's alpha."""
    col = np.asarray(color(N), np.float32) / 255.0
    a = col[..., 3]
    return col[..., :3] * a[..., None], a, np.asarray(outline(N), np.float32) / 255.0


def write_icon(png, inc, ico):
    """The window icon: at 256 px (png), embedded at 16 to 128 px (inc, RGBA), and the Windows .exe's icon (ico)."""
    big = icon(256)
    big.save(png)
    big.save(ico, sizes=[(n, n) for n in (16, 24, 32, 48, 64, 128, 256)],
             append_images=[icon(n) for n in (16, 24, 32, 48, 64, 128)])
    with open(inc, "w") as f:
        f.write("// Generated by tools/logo.py --icon (the REFALL planet, as data/icon.png): the window icon at a few sizes,\n"
                "// RGBA.\n#pragma once\n#include <cstdint>\n")
        for n in ICON_SIZES:
            data = np.asarray(icon(n), np.uint8).reshape(-1)
            f.write(f"\nstatic const uint8_t ICON_{n}[{len(data)}] = {{\n")
            for k in range(0, len(data), 32):
                f.write(",".join(str(v) for v in data[k:k + 32]) + ",\n")
            f.write("};\n")
        f.write("\nstruct IconImage { int size; const uint8_t* rgba; };\nstatic const IconImage ICON_IMAGES[] = {" +
                ", ".join(f"{{{n}, ICON_{n}}}" for n in ICON_SIZES) + "};\n")


def write_xbox(folder):
    """The Xbox package's pictures (its splash screen on the manifest's own colour)."""
    for name, n in (("StoreLogo", 50), ("Square44x44Logo", 44), ("Square150x150Logo", 150)):
        icon(n).save(os.path.join(folder, name + ".png"))
    im = Image.new("RGBA", (620, 300), (8, 10, 24, 255))
    im.alpha_composite(icon(164), (228, 68))
    im.save(os.path.join(folder, "SplashScreen.png"))


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out", nargs="?")
    ap.add_argument("--size", type=int)
    ap.add_argument("--outline", action="store_true")
    ap.add_argument("--icon", action="store_true", help="write every icon and picture of it the repository keeps")
    args = ap.parse_args()
    if args.icon:
        write_icon(os.path.join(ROOT, "data", "icon.png"), os.path.join(ROOT, "src", "icon.inc"),
                   os.path.join(ROOT, "data", "refall.ico"))
        write_xbox(os.path.join(ROOT, "xbox", "assets"))
        readme().save(os.path.join(ROOT, "docs", "logo.png"))
    elif args.out:
        (outline(args.size or 1024) if args.outline else color(args.size or 1024)).save(args.out)
    else:
        ap.error("an output: OUT.png or --icon")
