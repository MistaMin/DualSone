import subprocess, sys, time, ctypes, ctypes.wintypes as wt, csv, io, json
from pathlib import Path

QA = r"C:\Users\marco\Developer\DualSone\qa\2026-11-02-win-release"
WIN = r"C:\Users\marco\Developer\plugin-qa-skills\skills\plugin-daw-test\scripts\winlist_win.py"
OUT = Path(QA) / "knob-sweep"

tl = subprocess.run(["tasklist", "/FI", "IMAGENAME eq reaper.exe", "/FO", "CSV"],
                    capture_output=True, text=True).stdout
row = [r for r in csv.reader(io.StringIO(tl)) if len(r) > 1 and r[0].lower() == "reaper.exe"][0]
wins = json.loads(subprocess.run([sys.executable, WIN, "list", row[1]], capture_output=True, text=True).stdout)
hwnd = [w for w in wins if "DualSone" in w["title"]][0]["id"]

u = ctypes.windll.user32
u.SetWindowPos(hwnd, 0, 0, 0, 1520, 1000, 0x0002)
time.sleep(1.0)

def click_client(cx, cy):
    pt = wt.POINT(cx, cy)
    u.ClientToScreen(hwnd, ctypes.byref(pt))
    u.SetCursorPos(pt.x, pt.y)
    time.sleep(0.2)
    u.mouse_event(0x0002, 0, 0, 0, 0)  # left down
    time.sleep(0.1)
    u.mouse_event(0x0004, 0, 0, 0, 0)  # left up

def cap(name):
    subprocess.run([sys.executable, WIN, "capture", str(hwnd), str(OUT / name)],
                   capture_output=True, check=True)

# skin keys: logical x 300..528 (4 x 57), y 12..36; capture = client area with offset (8, 52), scale 1.5
skins = {"cyber": 328.5, "modern": 385.5, "dark": 442.5, "matrix": 499.5}
for name, lx in skins.items():
    cx = int(10 + lx * 1.5); cy = int(90 + 24 * 1.5)
    click_client(cx, cy)
    time.sleep(2.0)
    cap(f"skin_{name}.png")
    print("captured", name)
