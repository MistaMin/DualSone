import subprocess, sys, time, ctypes, csv, io, json
import numpy as np
from PIL import Image
WIN = r"C:\Users\marco\Developer\plugin-qa-skills\skills\plugin-daw-test\scripts\winlist_win.py"
tl = subprocess.run(["tasklist","/FI","IMAGENAME eq reaper.exe","/FO","CSV"],capture_output=True,text=True).stdout
row = [r for r in csv.reader(io.StringIO(tl)) if len(r)>1 and r[0].lower()=="reaper.exe"][0]
wins = json.loads(subprocess.run([sys.executable, WIN, "list", row[1]],capture_output=True,text=True).stdout)
frame = [w for w in wins if "DualSone" in w["title"]][0]["id"]
u = ctypes.windll.user32

# find JUCE child
import ctypes.wintypes as wt
found = []
CB = ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
def cb(h, lp):
    cls = ctypes.create_unicode_buffer(64); u.GetClassNameW(h, cls, 64)
    if cls.value.startswith("JUCE"):
        found.append(h)
    return True
u.EnumChildWindows(frame, CB(cb), 0)
juce = found[0]
print("juce child", juce)

OUT = r"qa\2026-11-02-win-release\knob-sweep"
base = np.asarray(Image.open(OUT + r"\skin_cyber.png").convert("RGB"), dtype=int)

def post_click(h, x, y):
    lp = (y << 16) | x
    u.PostMessageW(h, 0x0201, 1, lp)
    time.sleep(0.08)
    u.PostMessageW(h, 0x0202, 0, lp)

skins = {"modern": 385, "dark": 442, "matrix": 499}
for name, x in skins.items():
    post_click(juce, x, 24)
    time.sleep(1.5)
    subprocess.run([sys.executable, WIN, "capture", str(frame), OUT + f"\\skin_{name}.png"], check=True)
    im = np.asarray(Image.open(OUT + f"\\skin_{name}.png").convert("RGB"), dtype=int)
    print(name, "changed px vs cyber:", (np.abs(im-base).sum(axis=2)>12).sum())
