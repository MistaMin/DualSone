import subprocess, sys, time, ctypes, ctypes.wintypes as wt, csv, io, json
WIN = r"C:\Users\marco\Developer\plugin-qa-skills\skills\plugin-daw-test\scripts\winlist_win.py"
tl = subprocess.run(["tasklist","/FI","IMAGENAME eq reaper.exe","/FO","CSV"],capture_output=True,text=True).stdout
row = [r for r in csv.reader(io.StringIO(tl)) if len(r)>1 and r[0].lower()=="reaper.exe"][0]
wins = json.loads(subprocess.run([sys.executable, WIN, "list", row[1]],capture_output=True,text=True).stdout)
hwnd = [w for w in wins if "DualSone" in w["title"]][0]["id"]
u = ctypes.windll.user32
children = []
CB = ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)

def cb(h, lp):
    r = wt.RECT(); u.GetWindowRect(h, ctypes.byref(r))
    cls = ctypes.create_unicode_buffer(64); u.GetClassNameW(h, cls, 64)
    children.append((h, cls.value, (r.left, r.top, r.right, r.bottom)))
    return True

u.EnumChildWindows(hwnd, CB(cb), 0)
for c in children:
    print(c)
