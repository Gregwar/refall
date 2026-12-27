#!/usr/bin/env python3
"""Checks that every universe shows a stack it did not see built as the pieces it is made of.

The same game (same seed, same moves) is played twice: once in the universe from the start, once in another one first,
changing to it with "next song". The two pictures of the well must show the same pieces.

  tools/entrycheck.py SONGS_DIR OUT_DIR [--from "polar night"] [--skip-at 28] [--seed 3] [--only NAME,NAME] [--mode garbage] [-j 6]

writes OUT_DIR/sheet-N.png (each universe: built there on the left, met on the right) and prints how much each pair
differs (moving scenes always do a little: look at the sheets). Needs Pillow.
"""
import argparse, concurrent.futures as cf, os, re, subprocess
from PIL import Image, ImageChops, ImageDraw, ImageStat

ap = argparse.ArgumentParser()
ap.add_argument("songs"); ap.add_argument("out")
ap.add_argument("--exe", default="build/refall")
ap.add_argument("--from", dest="src", default="polar night")
ap.add_argument("--only", default="")
ap.add_argument("--skip-at", type=float, default=28)
ap.add_argument("--seed", default="3")
ap.add_argument("-j", type=int, default=6)
ap.add_argument("--mode", default="continuous", help="free play's mode (garbage: its stack, laid and not played)")
a = ap.parse_args()
os.makedirs(a.out, exist_ok=True)
names = [n.strip() for n in a.only.split(",") if n.strip()]
if not names:
    for l in subprocess.run([a.exe, "--list"], capture_output=True, text=True).stdout.splitlines():
        if m := re.match(r"([A-Z0-9][A-Z0-9 ]*?) +[a-z]", l): names.append(m[1])
at = a.skip_at + 1.8 + 4.7  # the game just back, before its first piece lands

def run(job):
    name, src = job
    out = os.path.join(a.out, name.replace(" ", "_") + ("-met" if src else "-built") + ".png")
    env = dict(os.environ, REFALL_TEST_PLAY="1", REFALL_TEST_SKIP=str(a.skip_at), REFALL_TEST_BONUS="0", REFALL_TEST_QUIT=str(at + 0.3),
               REFALL_TEST_SHOTS=f"{at}:{out}", XDG_DATA_HOME=out + ".xdg", XDG_CONFIG_HOME=out + ".xdg")
    if src: env["REFALL_TEST_FROM"] = src
    subprocess.run([a.exe, "--free", *(["--mode", a.mode] if a.mode != "continuous" else []), "--seed", a.seed, "--in-order", "--autoplay", "--size", "1280x720", "--universe", name, a.songs], env=env,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=600)
    return out

jobs = [(n, s) for n in names for s in ("", a.src if n.lower() != a.src else "neon")]
with cf.ThreadPoolExecutor(a.j) as ex: files = list(ex.map(run, jobs))
rows = []
for i, n in enumerate(names):
    p = [Image.open(f).convert("RGB").crop((480, 480, 800, 690)) if os.path.exists(f) else Image.new("RGB", (320, 210), "red") for f in files[2 * i:2 * i + 2]]
    d = sum(ImageStat.Stat(ImageChops.difference(*p)).mean) / 3
    rows.append((d, n, p)); print(f"{d:6.2f}  {n}")
rows.sort(key=lambda r: -r[0])
PER = 24
for k in range(0, len(rows), PER):
    part = rows[k:k + PER]
    sheet = Image.new("RGB", (3 * 660, 8 * 236), "black"); dr = ImageDraw.Draw(sheet)
    for i, (d, n, p) in enumerate(part):
        x, y = i % 3 * 660, i // 3 * 236
        sheet.paste(p[0], (x, y + 24)); sheet.paste(p[1], (x + 324, y + 24)); dr.text((x + 4, y + 6), f"{n}   built | met   {d:.1f}", fill="white")
    sheet.save(os.path.join(a.out, f"sheet-{k // PER + 1}.png"))
