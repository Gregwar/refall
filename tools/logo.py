#!/usr/bin/env python3
"""The REFALL logo drawn at any size, for the icons, the README and the videos: the ringed planet of the game's menu
(src/menulogo.cpp, the same model), a banded blue planet, a wide gold ring round it and pieces of the game standing just
over the ring, their shadows on it, with the word letter-spaced under it. Two looks: "color" (the logo) and "outline" (its
white contours only, to lay over a picture). The icon is the planet and its ring closer, steeper, to fill the square, with
fewer and larger pieces the smaller it is.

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

GLOBE = 150.0  # the planet's radius (units)
GOLD, AMBER = (255, 204, 84), (242, 140, 56)
BLUE, PINK, PURPLE, RED, GREEN = (69, 196, 255), (255, 122, 194), (162, 123, 255), (255, 92, 92), (47, 214, 166)
T, L, S, O, I = ([(0, 0), (1, 0), (2, 0), (1, 1)], [(0, 0), (1, 0), (2, 0), (2, 1)], [(0, 0), (1, 0), (1, 1), (2, 1)],
                 [(0, 0), (1, 0), (0, 1), (1, 1)], [(0, 0), (1, 0), (2, 0), (3, 0)])


class Scene:
    """What is drawn: `tilt` turned in the picture, `lean` how much of the ring's top is seen (radians), the ring's `bands`
    (inner and outer radius, colour), its thickness, the pieces (cells, colour, place on the ring in radians, 0 .. pi the near
    half), a cell's size, how high they stand, the middle of their way; `bright` how far their faces keep their plain colour (small)."""

    def __init__(self, tilt, lean, bands, pieces, cell, over=17.0, way=None, thick=8.0, seams=True, stripes=3, bright=0.0):
        self.tilt, self.lean, self.bands, self.pieces, self.cell, self.over = tilt, lean, bands, pieces, cell, over
        self.way = way or (bands[0][0] + bands[-1][1]) / 2
        self.thick, self.seams, self.stripes, self.bright = thick, seams, stripes, bright


def menu(t=0.0):
    """The menu's, `t` seconds into its motion."""
    return Scene(-0.24, 0.27, [(256, 300, AMBER), (300, 345, GOLD)],
                 [(c, col, t * 0.11 + k * math.tau / 5 + 0.35) for k, (c, col) in
                  enumerate(((T, BLUE), (L, PINK), (S, PURPLE), (O, RED), (I, GREEN)))], 30.0)


def icon_scene(N):
    if N > 80:
        return Scene(-0.42, 0.36, [(194, 226, AMBER), (226, 262, GOLD)],
                     [(T, PINK, 1.52), (O, RED, 5.62), (L, GREEN, 2.62)], 36.0, thick=9.0)
    if N > 40:
        return Scene(-0.42, 0.38, [(190, 222, AMBER), (222, 262, GOLD)], [(T, PINK, 1.80), (O, RED, 5.62)], 46.0, thick=11.0)
    return Scene(-0.42, 0.40, [(188, 262, GOLD)], [(T, PINK, 1.72)] if N > 20 else [(O, PINK, 1.35)], 62.0 if N > 20 else 78.0,
                 over=12.0, thick=14.0, seams=False, stripes=2, bright=0.45)


def _smooth(a, b, x):
    q = np.clip((x - a) / (b - a), 0, 1)
    return q * q * (3 - 2 * q)


def _mix(a, b, k):
    return np.asarray(a, np.float32) * (1 - k) + np.asarray(b, np.float32) * k


class _View:
    """The ring's own frame (along its long axis, toward us, up from its plane) and the picture's (pixels, y down)."""

    def __init__(self, scene, cx, cy, k):
        self.cx, self.cy, self.k = cx, cy, k
        self.ct, self.st, self.cl, self.sl = math.cos(scene.tilt), math.sin(scene.tilt), math.cos(scene.lean), math.sin(scene.lean)
        lx, ly, lz = -0.50, 0.62, 0.60  # (x right, y up, z to us)
        x, y = lx * self.ct - ly * self.st, lx * self.st + ly * self.ct
        v = np.array([x, lz * self.cl - y * self.sl, y * self.cl + lz * self.sl])
        self.light = v / np.linalg.norm(v)

    def at(self, p):
        x, y = p[0], p[1] * self.sl - p[2] * self.cl
        return self.cx + (x * self.ct - y * self.st) * self.k, self.cy + (x * self.st + y * self.ct) * self.k

    def depth(self, p):
        return p[1] * self.cl + p[2] * self.sl

    def shade(self, c, p, n):  # the light on a face, the planet's shadow
        ln = float(n @ self.light)
        s = float(_smooth(-0.35, 0.85, ln))
        q = np.array(c, np.float32) * _mix((0.42, 0.33, 0.66), (1, 1, 1), s)
        q = _mix(q, (255, 243, 220), 0.12 * float(_smooth(0.70, 1.0, ln)))
        along = float(p @ self.light)
        if along < 0:
            off = math.sqrt(max(0.0, float(p @ p) - along * along))
            q = q * _mix((1, 1, 1), (0.42, 0.32, 0.62), float(_smooth(GLOBE + 9, GLOBE - 9, off)))
        return q


def _cubes(scene, v):
    """The pieces' cubes, far to near: (depth, middle, axes, half its side, colour)."""
    out = []
    for i, (cells, colour, a) in enumerate(scene.pieces):
        turn = a + 0.28 * math.sin(2 * a)  # (along the way, a little toward us)
        at = np.array([math.cos(a), math.sin(a), 0]) * scene.way
        along, up, away = np.array([-math.sin(turn), math.cos(turn), 0]), np.array([0, 0, 1.0]), np.array([math.cos(turn), math.sin(turn), 0])
        wide = max(x for x, _ in cells) + 1
        for x, y in cells:
            m = at - along * ((x - 0.5 * (wide - 1)) * scene.cell) + up * (scene.over + (y + 0.5) * scene.cell)
            out.append((v.depth(m), m, (along, up, away), (0.468 if scene.seams else 0.502) * scene.cell, colour))
    return sorted(out, key=lambda c: c[0])


def _faces(cube, v):
    _, m, ax, half, colour = cube
    for i in range(3):
        n = ax[i] * (-1 if v.depth(ax[i]) < 0 else 1)
        if v.depth(n) <= 1e-3:
            continue
        a, b, c = ax[(i + 1) % 3] * half, ax[(i + 2) % 3] * half, m + n * half
        yield [v.at(c + p) for p in (-a - b, a - b, a + b, b - a)], v.shade(colour, c, n)


def _render(scene, W, H, cx, cy, k):
    """W x H, transparent, the planet's middle at (cx, cy), k pixels to a unit."""
    v = _View(scene, cx, cy, k)
    y, x = np.mgrid[0:H, 0:W].astype(np.float32) + 0.5
    qx, qy = (x - cx) / k, (y - cy) / k
    px, py = qx * v.ct + qy * v.st, qy * v.ct - qx * v.st
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    inner, outer = scene.bands[0][0], scene.bands[-1][1]

    def lay(rgb, mask):
        im.alpha_composite(Image.fromarray(np.dstack([np.clip(rgb, 0, 255), mask * 255.0]).astype(np.uint8), "RGBA"))

    ex, ey = px, py / v.sl
    r = np.hypot(ex, ey)
    along = ex * v.light[0] + ey * v.light[1]
    dusk = np.where(along < 0, _smooth(GLOBE + 9, GLOBE - 9, np.sqrt(np.maximum(0, r * r - along * along))), 0)
    shade = np.ones((H, W), np.float32)
    for cells, _, a in scene.pieces:
        turn, low = a + 0.28 * math.sin(2 * a), scene.over + 0.35 * scene.cell
        fx, fy = math.cos(a) * scene.way - v.light[0] * low / v.light[2], math.sin(a) * scene.way - v.light[1] * low / v.light[2]
        dx, dy = ex - fx, ey - fy
        bx = np.abs(-dx * math.sin(turn) + dy * math.cos(turn)) - 0.5 * (max(c for c, _ in cells) + 1) * scene.cell
        by = np.abs(dx * math.cos(turn) + dy * math.sin(turn)) - 0.42 * scene.cell
        shade *= _smooth(-9, 9, np.hypot(np.maximum(bx, 0), np.maximum(by, 0)) + np.minimum(np.maximum(bx, by), 0))

    def band(side):
        for r0, r1, tone in (reversed(scene.bands) if side < 0 else scene.bands):
            top = (r >= r0) & (r < r1) & (ey * side >= 0)
            edge = np.zeros_like(top)
            for i in range(1, 7):
                gy = (py - scene.thick * v.cl * i / 6) / v.sl
                g = np.hypot(px, gy)
                edge |= (g >= r0) & (g < r1) & (gy * side >= 0)
            c = np.array(tone, np.float32) * _mix((0.92, 0.84, 0.86), (1, 1, 1), (0.5 + 0.5 * np.cos(np.arctan2(ey, ex) + 2.3))[..., None])
            c = c * _mix((0.56, 0.36, 0.52), (1, 1, 1), shade[..., None])
            c = np.where(top[..., None], c, np.array(tone, np.float32) * (0.62, 0.42, 0.50))
            lay(c * _mix((1, 1, 1), (0.42, 0.30, 0.62), dusk[..., None]), (top | edge).astype(np.float32))

    def planet():
        d = np.hypot(px, py)
        lx, ly = px / GLOBE, py / GLOBE
        z = np.sqrt(np.maximum(0, 1 - lx * lx - ly * ly))
        n = np.dstack([lx, ly * v.sl + z * v.cl, z * v.sl - ly * v.cl])
        lat = 0.13 - n[..., 2]
        light = (np.abs(lat + 0.30) < 0.13) | (np.abs(lat - 0.12) < 0.075) | (np.abs(lat - 0.55) < 0.12)
        if scene.stripes < 3:
            light = (np.abs(lat + 0.34) < 0.17) | (np.abs(lat - 0.22) < 0.15)
        c = np.where(light[..., None], np.float32([134, 163, 255]), np.float32([79, 109, 255]))
        ln = n @ v.light
        c = c * _mix((0.40, 0.31, 0.72), (1, 1, 1), _smooth(-0.30, 0.80, ln)[..., None])
        c = _mix(c, (255, 243, 220), 0.20 * _smooth(0.72, 1.0, ln)[..., None])
        s = n * GLOBE - v.light * (n[..., 2:] * GLOBE / v.light[2])
        g = np.hypot(s[..., 0], s[..., 1])
        ringed = np.where(n[..., 2] < 0, _smooth(inner - 9, inner + 9, g) * _smooth(outer + 9, outer - 9, g), 0)
        lay(c * _mix((1, 1, 1), (0.56, 0.45, 0.80), ringed[..., None]), (d <= GLOBE).astype(np.float32))

    cubes = _cubes(scene, v)

    def pieces(near):
        d = ImageDraw.Draw(im)
        for cube in cubes:
            if (cube[0] >= 0) == near:
                for pts, c in _faces(cube, v):
                    d.polygon(pts, fill=tuple(int(q) for q in np.clip(_mix(c, cube[4], scene.bright), 0, 255)) + (255,))

    band(-1)
    pieces(False)
    planet()
    band(1)
    pieces(True)
    return im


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
    im = _shrink(_render(menu(t), n, n, n / 2, 0.40 * n, 0.40 * n / 345), (N, N))
    if word:
        _word(im, N, word, ss=ss)
    return im


def outline(N, t=0.0, ss=SS):
    """Its white contours alone (the planet, the ring's edges, the pieces, the word), as an L image."""
    n = N * ss
    scene, w = menu(t), max(1, round(0.0058 * n))
    v = _View(scene, n / 2, 0.40 * n, 0.40 * n / 345)
    im = Image.new("L", (n, n), 0)
    d = ImageDraw.Draw(im)
    a = np.linspace(0, math.pi, 240)

    def ring(side):
        for r in (scene.bands[0][0], scene.bands[-1][1]):
            d.line([v.at((r * math.cos(q), side * r * math.sin(q), 0)) for q in a], fill=255, width=w, joint="curve")

    def pieces(near):
        for cube in _cubes(scene, v):
            if (cube[0] >= 0) == near:
                for pts, _ in _faces(cube, v):
                    d.polygon(pts, fill=0)
                    d.line(pts + pts[:1], fill=255, width=max(1, round(0.7 * w)), joint="curve")

    ring(-1)
    pieces(False)
    g = GLOBE * v.k
    d.ellipse((v.cx - g, v.cy - g, v.cx + g, v.cy + g), fill=0, outline=255, width=w)
    ring(1)
    pieces(True)
    out = Image.new("RGBA", (N, N), (255, 255, 255, 0))
    out.putalpha(im.resize((N, N), Image.BOX))
    _word(out, N, "REFALL", ss=ss)
    return out.getchannel("A")


def icon(N):
    """The icon: the planet and its ring filling the square."""
    ss = max(SS, 512 // N)
    n = N * ss
    scene = icon_scene(N)
    return _shrink(_render(scene, n, n, 0.5 * n, (0.57 if N > 40 else 0.51) * n, 0.485 * n / scene.bands[-1][1]), (N, N))


def readme():
    """The README's: 640 x 440, the word in the planet's blue."""
    ss = SS
    im = _shrink(_render(menu(9.0), 640 * ss, 440 * ss, 320 * ss, 150 * ss, 290 * ss / 345), (640, 440))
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
