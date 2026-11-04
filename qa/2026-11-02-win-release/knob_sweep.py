import json, subprocess, sys, time, ctypes, ctypes.wintypes as wt
import numpy as np
from PIL import Image
from pathlib import Path

QA = r"C:\Users\marco\Developer\DualSone\qa\2026-11-02-win-release"
RQA = r"C:\Users\marco\Developer\plugin-qa-skills\skills\plugin-daw-test\scripts\reaper_qa.py"
WIN = r"C:\Users\marco\Developer\plugin-qa-skills\skills\plugin-daw-test\scripts\winlist_win.py"
OUT = QA + r"\knob-sweep"
import os; os.makedirs(OUT, exist_ok=True)

def call(*args):
    r = subprocess.run([sys.executable, RQA, "call", "--qa-dir", QA, *args],
                       capture_output=True, text=True)
    return r.stdout.strip()

# find the FX window of the running REAPER
plist = None
# get reaper pid from tasklist
tl = subprocess.run(["tasklist", "/FI", "IMAGENAME eq reaper.exe", "/FO", "CSV"],
                    capture_output=True, text=True).stdout
import csv, io
row = [r for r in csv.reader(io.StringIO(tl)) if len(r) > 1 and r[0].lower() == "reaper.exe"][0]
pid = row[1]
wins = json.loads(subprocess.run([sys.executable, WIN, "list", pid], capture_output=True, text=True).stdout)
fx = [w for w in wins if "DualSone" in w["title"]][0]
hwnd = fx["id"]
print("fx window", hwnd, fx["title"], fx["width"], fx["height"])

ctypes.windll.user32.SetWindowPos(hwnd, 0, 0, 0, 1520, 1000, 0x0002)
time.sleep(1.5)

def cap(name):
    subprocess.run([sys.executable, WIN, "capture", str(hwnd), str(Path(OUT)/name)],
                   capture_output=True, check=True)

# knobs: index, logical rect (editor coords), from Params.h order + design csv / section origins
# sections: Main (16,288), Slow (328,288), Fast (660,288); scale 1.5, offset ~ (8, 52) in the 1520 capture
knobs = {
    2:  ("threshold",   16, 288),   # main bottom row via design csv
    3:  ("mix",         16, 288),
    4:  ("output",      16, 288),
    6:  ("slowRatio",  328, 288),
    7:  ("slowAttack", 328, 288),
    8:  ("slowRelease",328, 288),
    11: ("fastCrest",  660, 288),
    12: ("fastRatio",  660, 288),
    13: ("fastAttack", 660, 288),
    14: ("fastRelease",660, 288),
    15: ("fastLookahead",660, 288),
    16: ("input",       16, 288),
}
design = {}
for line in open(r"C:\Users\marco\Developer\DualSone\Designs\DualLoudnessComp.csv"):
    p = line.strip().split(",")
    if len(p) >= 9 and p[0] not in ("id",) and not p[0].startswith("GoodLookinUI"):
        design[p[0]] = tuple(float(v) for v in p[5:9])

results = {}
for idx, (pid_, sx, sy) in knobs.items():
    x, y, w, h = design[pid_]
    # capture at min and max
    call("set_param", f"index={idx}", "value=0.0"); time.sleep(1.2); cap(f"p{idx}_min.png")
    call("set_param", f"index={idx}", "value=1.0"); time.sleep(1.2); cap(f"p{idx}_max.png")
    A = np.asarray(Image.open(Path(OUT)/f"p{idx}_min.png").convert("RGB"), dtype=int)
    B = np.asarray(Image.open(Path(OUT)/f"p{idx}_max.png").convert("RGB"), dtype=int)
    d = np.abs(A - B).sum(axis=2) > 12
    # expected knob rect in capture coords (scale 1.5 + window offset 8,52 measured earlier as ~ (12? ,52))
    rx0, ry0 = int(8 + (sx + x) * 1.5), int(52 + (sy + y) * 1.5)
    rx1, ry1 = int(8 + (sx + x + w) * 1.5), int(52 + (sy + y + h) * 1.5)
    sub = d[max(0,ry0):ry1, max(0,rx0):rx1]
    ys, xs = np.nonzero(d)
    region = f"x{xs.min()}-{xs.max()} y{ys.min()}-{ys.max()}" if len(xs) else "none"
    results[idx] = (pid_, int(d.sum()), int(sub.sum()), region, (rx0, ry0, rx1, ry1))
    print(f"{idx:2d} {pid_:14s} total={d.sum():6d} in-knob={int(sub.sum()):6d} knob-rect={rx0},{ry0}-{rx1},{ry1} diff-region={region}")

print(json.dumps({str(k): v for k, v in results.items()}))
