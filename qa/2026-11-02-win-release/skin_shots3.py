import subprocess, sys, time, json, os
import numpy as np
from PIL import Image

QA = r"C:\Users\marco\Developer\DualSone\qa\2026-11-02-win-release"
RQA = r"C:\Users\marco\Developer\plugin-qa-skills\skills\plugin-daw-test\scripts\reaper_qa.py"
WIN = r"C:\Users\marco\Developer\plugin-qa-skills\skills\plugin-daw-test\scripts\winlist_win.py"
OUT = QA + r"\knob-sweep"
SETTINGS = r"C:\Users\marco\Developer\DualSone\qa\2026-11-02-win-release\DualSone.settings"
REAL_SETTINGS_DIR = r"C:\Users\marco\AppData\Roaming\OpenGrid"
REAL_SETTINGS = REAL_SETTINGS_DIR + r"\DualSone.settings"

def call(*args):
    r = subprocess.run([sys.executable, RQA, "call", "--qa-dir", QA, *args],
                       capture_output=True, text=True)
    return r.stdout.strip()

def cap(frame, name):
    subprocess.run([sys.executable, WIN, "capture", str(frame), OUT + "\\" + name],
                   capture_output=True, check=True)

import csv, io, ctypes
tl = subprocess.run(["tasklist", "/FI", "IMAGENAME eq reaper.exe", "/FO", "CSV"],
                    capture_output=True, text=True).stdout
row = [r for r in csv.reader(io.StringIO(tl)) if len(r) > 1 and r[0].lower() == "reaper.exe"][0]

def fx_hwnd():
    wins = json.loads(subprocess.run([sys.executable, WIN, "list", row[1]],
                                     capture_output=True, text=True).stdout)
    return [w for w in wins if "DualSone" in w["title"]][0]["id"]

base = np.asarray(Image.open(OUT + r"\skin_cyber.png").convert("RGB"), dtype=int)
os.makedirs(REAL_SETTINGS_DIR, exist_ok=True)

for idx, name in [(1, "modern"), (2, "dark"), (3, "matrix"), (0, "cyber2")]:
    with open(REAL_SETTINGS, "w") as f:
        f.write('<?xml version="1.0" encoding="UTF-8"?>\n<PROPERTIES>\n  <VALUE name="skin" val="%d"/>\n</PROPERTIES>\n' % idx)
    print(call("show", "open=0"))
    time.sleep(1.0)
    print(call("show", "open=1"))
    time.sleep(2.0)
    h = fx_hwnd()
    ctypes.windll.user32.SetWindowPos(h, 0, 0, 0, 1520, 1000, 0x0002)
    time.sleep(1.0)
    cap(h, f"skin_{name}.png")
    im = np.asarray(Image.open(OUT + f"\\skin_{name}.png").convert("RGB"), dtype=int)
    print(name, "changed px vs cyber:", int((np.abs(im - base).sum(axis=2) > 12).sum()))
