#!/usr/bin/env python3
"""The REFALL logo drawn at any size, for the icons, the README and the videos: the planet of the game's menu
(src/menulogo.cpp, the same model), banded and blue, three pieces of the game going round it, each with a thin trail of its
colour behind it, and the word letter-spaced under it. Two looks: "color" (the logo) and "outline" (its white contours
only, to lay over a picture). The icon is the same closer, to fill the square, with fewer and larger pieces the smaller it is.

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

GLOBE, WAY, REACH = 162.0, 268.0, 325.0  # the planet's radius, the pieces' way round it, all of it (units)
GOLD, PINK, GREEN = (255, 204, 84), (255, 122, 194), (47, 214, 166)
# the pieces: their cells along the way and up, their middle
T, L, O = (((0, 0), (1, 0), (2, 0), (1, 1)), (1, 0.4)), (((0, 0), (1, 0), (2, 0), (2, 1)), (1, 0.4)), (((0, 0), (1, 0), (0, 1), (1, 1)), (0.5, 0.5))


class Scene:
    """What is drawn: `tilt` turned in the picture, `lean` how much of the way's top is seen (radians), the pieces (cells and
    middle, colour, place on the way, turned on itself, nodding: radians, 0 .. pi the near half), a cell's size, the planet's
    radius, the way's; a trail's length (radians) and half its width; `bright` how far the faces keep their plain colour (small)."""

    def __init__(self, tilt, lean, pieces, cell, globe=GLOBE, way=WAY, trail=1.75, width=13.0, seams=True, stripes=3, bright=0.0):
        self.tilt, self.lean, self.pieces, self.cell, self.globe, self.way = tilt, lean, pieces, cell, globe, way
        self.trail, self.width, self.seams, self.stripes, self.bright = trail, width, seams, stripes, bright


def menu(t=0.0):
    """The menu's, `t` seconds into its motion."""
    p = []
    for i, (shape, colour) in enumerate(((T, GOLD), (L, PINK), (O, GREEN))):
        a = t * 0.24 + i * math.tau / 3 + 0.9
        p.append((shape, colour, a, a + t * 0.30 + i * 1.3, 0.22 * math.sin(t * 0.45 + i * 2.1)))
    return Scene(-0.28, 0.34, p, 34.0)


def icon_scene(N):
    if N > 80:
        return Scene(-0.36, 0.42, [(T, GOLD, 2.05, 1.72, 0.05), (L, PINK, 6.10, 0.95, 0.10), (O, GREEN, 4.05, 1.0, -0.05)], 41.0,
                     globe=156.0, way=226.0, trail=1.6, width=15.0, bright=0.30)
    if N > 40:
        return Scene(-0.36, 0.42, [(T, GOLD, 2.05, 1.72, 0.05), (O, PINK, 5.95, 1.15, 0.05)], 50.0, globe=160.0, way=222.0, trail=2.2, width=19.0, bright=0.45)
    return Scene(-0.40, 0.42, [(T if N > 20 else O, GOLD, 1.95, 1.65, 0.0)], 66.0 if N > 20 else 84.0, globe=172.0, way=218.0, trail=3.6,
                 width=26.0, seams=False, stripes=2, bright=0.60)


def _smooth(a, b, x):
    q = np.clip((x - a) / (b - a), 0, 1)
    return q * q * (3 - 2 * q)


def _mix(a, b, k):
    return np.asarray(a, np.float32) * (1 - k) + np.asarray(b, np.float32) * k


class _View:
    """The way's own frame (along its long axis, toward us, up from its plane) and the picture's (pixels, y down)."""

    def __init__(self, scene, cx, cy, k):
        self.cx, self.cy, self.k, self.globe = cx, cy, k, scene.globe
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
            q = q * _mix((1, 1, 1), (0.42, 0.32, 0.62), float(_smooth(self.globe + 9, self.globe - 9, off)))
        return q


def _cubes(scene, v):
    """The pieces' cubes, far to near: (depth, middle, axes, half its side, colour, whether its piece is not behind the planet)."""
    out = []
    for (cells, (mx, my)), colour, a, turn, nod in scene.pieces:
        at, z = np.array([math.cos(a), math.sin(a), 0]) * scene.way, np.array([0, 0, 1.0])
        along, over = np.array([math.sin(turn), -math.cos(turn), 0]), np.array([math.cos(turn), math.sin(turn), 0])
        up, away = z * math.cos(nod) + over * math.sin(nod), over * math.cos(nod) - z * math.sin(nod)
        near = at[1] >= 0 or math.hypot(at[0], at[1] * v.sl) > scene.globe + 1.6 * scene.cell  # (beside it, its trail must not cross it)
        for x, y in cells:
            m = at + along * ((x - mx) * scene.cell) + up * ((y - my) * scene.cell)
            out.append((v.depth(m), m, (along, up, away), (0.468 if scene.seams else 0.502) * scene.cell, colour, near))
    return sorted(out, key=lambda c: c[0])


def _faces(cube, v):
    _, m, ax, half, colour, _ = cube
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
    G = scene.globe

    def lay(rgb, mask):
        im.alpha_composite(Image.fromarray(np.dstack([np.clip(rgb, 0, 255), mask * 255.0]).astype(np.uint8), "RGBA"))

    ex, ey = px, py / v.sl
    r, at = np.hypot(ex, ey), np.arctan2(ey, ex)

    def trails(side):  # a line in the way's plane, thinner and fainter the farther behind its piece
        for _, tone, a, _, _ in scene.pieces:
            q = np.clip(1 - np.mod(a - at, math.tau) / scene.trail, 0, 1)
            on = (np.abs(r - scene.way) < scene.width * q ** 0.8) & (ey * side >= 0)
            lay(_mix(tone, (255, 255, 255), 0.30 * q[..., None] ** 3), on * 0.9 * q ** 1.25)

    def planet():
        d = np.hypot(px, py)
        lx, ly = px / G, py / G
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
        lay(c, (d <= G).astype(np.float32))

    cubes = _cubes(scene, v)

    def pieces(near):
        d = ImageDraw.Draw(im)
        for cube in cubes:
            if cube[5] == near:
                for pts, c in _faces(cube, v):
                    d.polygon(pts, fill=tuple(int(q) for q in np.clip(_mix(c, cube[4], scene.bright), 0, 255)) + (255,))

    trails(-1)
    pieces(False)
    planet()
    trails(1)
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
    im = _shrink(_render(menu(t), n, n, n / 2, 0.40 * n, 0.40 * n / 325), (N, N))
    if word:
        _word(im, N, word, ss=ss)
    return im


def outline(N, t=0.0, ss=SS):
    """Its white contours alone (the planet, the trails, the pieces, the word), as an L image."""
    n = N * ss
    scene, w = menu(t), max(1, round(0.0058 * n))
    v = _View(scene, n / 2, 0.40 * n, 0.40 * n / 325)
    im = Image.new("L", (n, n), 0)
    d = ImageDraw.Draw(im)

    def trails(side):
        for _, _, a, _, _ in scene.pieces:
            way = [a - scene.trail * i / 90 for i in range(91)]
            for i in range(90):
                if math.sin(way[i]) * side >= 0:
                    d.line([v.at((scene.way * math.cos(q), scene.way * math.sin(q), 0)) for q in way[i:i + 2]], fill=int(255 * (1 - i / 90)), width=w)

    def pieces(near):
        for cube in _cubes(scene, v):
            if cube[5] == near:
                for pts, _ in _faces(cube, v):
                    d.polygon(pts, fill=0)
                    d.line(pts + pts[:1], fill=255, width=max(1, round(0.7 * w)), joint="curve")

    trails(-1)
    pieces(False)
    g = scene.globe * v.k
    d.ellipse((v.cx - g, v.cy - g, v.cx + g, v.cy + g), fill=0, outline=255, width=w)
    trails(1)
    pieces(True)
    out = Image.new("RGBA", (N, N), (255, 255, 255, 0))
    out.putalpha(im.resize((N, N), Image.BOX))
    _word(out, N, "REFALL", ss=ss)
    return out.getchannel("A")


def icon(N):
    """The icon: the planet and its pieces filling the square."""
    ss = max(SS, 512 // N)
    n = N * ss
    scene = icon_scene(N)
    return _shrink(_render(scene, n, n, 0.5 * n, 0.5 * n, 0.49 * n / (262 if N > 80 else 256 if N > 40 else 248)), (N, N))


def readme():
    """The README's: 640 x 440, the word in the planet's blue."""
    ss = SS
    im = _shrink(_render(menu(20.0), 640 * ss, 440 * ss, 320 * ss, 160 * ss, 290 * ss / 325), (640, 440))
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
