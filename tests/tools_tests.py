#!/usr/bin/env python3
"""Tests for the offline tools: dlc_render, collect_licenses.py, build_user_manual.py and report.py.

    python3 tests/tools_tests.py <path to dlc_render>

Everything is written inside a temporary folder that is removed afterwards; the repository is only read.
"""
import importlib.util
import json
import os
import stat
import struct
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

sys.dont_write_bytecode = True   # importing the tools must not leave __pycache__ in tools/

ROOT = Path(__file__).resolve().parents[1]
RENDER = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else None
failures = 0


def check(ok, name, detail=""):
    global failures
    print(("PASS  " if ok else "FAIL  ") + name + (f"  -- {detail}" if detail else ""))
    failures += 0 if ok else 1


def write_wav(path, seconds, rate=48000):
    with wave.open(str(path), "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(rate)
        n = int(seconds * rate)
        w.writeframes(b"".join(struct.pack("<hh", (i * 7919) % 20000 - 10000, (i * 104729) % 20000 - 10000) for i in range(n)))


def holds(path, data):
    return path.exists() and path.read_bytes() == data


def render(*args):
    return subprocess.run([str(RENDER), *map(str, args)], capture_output=True, text=True)


def load(name):
    spec = importlib.util.spec_from_file_location(name, ROOT / "tools" / f"{name}.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def render_tests(tmp):
    src, empty = tmp / "in.wav", tmp / "empty.wav"
    write_wav(src, 1.0)
    write_wav(empty, 0.0)
    keep = b"an existing file that must survive"

    out = tmp / "out.wav"
    r = render(src, out, "--stats", tmp / "s.json", "--trace", tmp / "t.csv", "threshold=-30.4", "mode=2", "slowOn=0")
    stats = json.loads((tmp / "s.json").read_text()) if (tmp / "s.json").exists() else {}
    check(r.returncode == 0 and out.stat().st_size > 1000 and (tmp / "t.csv").read_text().startswith("t,")
          and stats.get("params", {}).get("threshold") == -30 and stats.get("params", {}).get("mode") == 2,
          "render: writes audio, stats and trace; whole-step values snap as the host's parameter does",
          f"exit {r.returncode}, threshold {stats.get('params', {}).get('threshold')}")
    leftovers = [p.name for p in tmp.iterdir() if p.name.startswith(".") or "temp" in p.name.lower()]
    check(not leftovers, "render: no temporary file is left beside the output", ", ".join(leftovers))

    dest = tmp / "keep.xyz"
    dest.write_bytes(keep)
    r = render(src, dest)
    check(r.returncode != 0 and holds(dest, keep), "render: an unsupported format fails and leaves the existing file",
          r.stderr.strip())

    dest = tmp / "keep.wav"
    bad = []
    for arg in ["slowRatio=0", "threshold=nan", "input=inf", "threshold=abc", "threshold=", "mode=1.5", "mode=4", "slowOn=2",
                "detector=-1", "fastAttack=0.1", "nosuch=1", "threshold"]:
        dest.write_bytes(keep)
        r = render(src, dest, "--stats", tmp / "bad.json", arg)
        if r.returncode == 0 or not holds(dest, keep) or (tmp / "bad.json").exists():
            bad.append(arg)
    check(not bad, "render: unknown IDs, malformed, non-finite, out-of-range and between-step values are rejected, nothing written",
          "accepted: " + ", ".join(bad) if bad else "12 invalid arguments rejected")

    r = render(empty, tmp / "e.wav", "--stats", tmp / "e.json")
    check(r.returncode != 0 and not (tmp / "e.wav").exists() and not (tmp / "e.json").exists(),
          "render: an input with no samples is an error (no division by zero, nothing written)", r.stderr.strip())

    locked = tmp / "locked"
    locked.mkdir()
    (locked / "out.wav").write_bytes(keep)
    locked.chmod(stat.S_IRUSR | stat.S_IXUSR)
    try:
        r = render(src, locked / "out.wav")
        check(r.returncode != 0 and holds(locked / "out.wav", keep),
              "render: a folder that cannot be written fails and leaves the existing file", r.stderr.strip())
        r = render(src, "-", "--stats", locked / "s.json")
        check(r.returncode != 0, "render: statistics that cannot be written fail the run", r.stderr.strip())
        r = render(src, "-", "--trace", locked / "t.csv")
        check(r.returncode != 0, "render: a trace that cannot be written fails the run", r.stderr.strip())
    finally:
        locked.chmod(stat.S_IRWXU)


def license_tests(tmp):
    lic = load("collect_licenses")
    fake = tmp / "deps"
    for rel in ["juce/LICENSE.md", "juce/modules/juce_graphics/image_formats/jpglib/README", "clap/LICENSE.md",
                "clap/clap-libs/clap/LICENSE", "clap/clap-libs/clap-helpers/LICENSE", "glui/LICENSE"]:
        (fake / rel).parent.mkdir(parents=True, exist_ok=True)
        (fake / rel).write_text(rel + "\n")
    build = tmp / "build"
    build.mkdir()
    (build / "CMakeCache.txt").write_text(f"JUCE_ROOT:PATH={fake / 'juce'}\nDUALSONE_CLAP_EXT_SOURCE:PATH={fake / 'clap'}\n"
                                          f"GOODLOOKINUI_ROOT:PATH={fake / 'glui'}\nDUALSONE_AAX_SDK:PATH={tmp / 'none'}\n")

    def run(dest):
        sys.argv = ["collect_licenses.py", str(build), str(dest), "mac"]
        try:
            lic.main()
            return None
        except SystemExit as e:
            return str(e)

    dest = tmp / "Licenses"
    first, again = run(dest), run(dest)
    index = (dest / "INDEX.txt").read_text().splitlines() if (dest / "INDEX.txt").exists() else []
    check(first is None and again is None and "JUCE/LICENSE.md" in index, "licenses: collects, and collects again over its own output",
          f"{len(index) - 1} files listed")

    unrelated = tmp / "unrelated"
    unrelated.mkdir()
    (unrelated / "INDEX.txt").write_text("my own index\n")
    (unrelated / "notes.txt").write_text("precious\n")
    refused = run(unrelated)
    check(refused is not None and (unrelated / "notes.txt").read_text() == "precious\n" and (unrelated / "INDEX.txt").exists(),
          "licenses: a folder with an INDEX.txt it did not write is refused and untouched", refused or "NOT refused")

    (dest / "JUCE" / "mine.txt").write_text("added by hand\n")
    refused = run(dest)
    check(refused is not None and (dest / "JUCE" / "mine.txt").exists() and (dest / "JUCE/LICENSE.md").exists(),
          "licenses: its own bundle with an extra file is refused and untouched", refused or "NOT refused")
    (dest / "JUCE" / "mine.txt").unlink(missing_ok=True)

    outside = tmp / "outside.txt"
    outside.write_text("outside\n")
    (dest / "link").symlink_to(outside)
    refused = run(dest)
    check(refused is not None and outside.exists(), "licenses: a bundle with a symbolic link is refused", refused or "NOT refused")


def manual_tests(tmp):
    if importlib.util.find_spec("reportlab") is None or importlib.util.find_spec("PIL") is None:
        print("SKIP  manual: reportlab and Pillow are not installed")
        return
    man = load("build_user_manual")
    groups = dict(man.read_parameters())
    names = [g for g, _ in man.read_parameters()]
    main_rows = [row[0] for row in groups.get("Main", [])]
    check(names.count("Main") == 1 and {"Input", "Autogain", "Delta"} <= set(main_rows),
          "manual: one Main table that holds Input, Autogain and Delta", ", ".join(names))

    def build(markdown):
        docs = tmp / "docs"
        docs.mkdir(exist_ok=True)
        (docs / "USER_MANUAL.md").write_text(markdown)
        man.DOC, man.OUT = docs, tmp / "manual.pdf"
        try:
            man.main()
            return None
        except SystemExit as e:
            return str(e)

    err = build("# DualSone User Manual\n\n|---|---|\n")
    check(err is not None and "table with no rows" in err, "manual: a table of separator lines only is reported, not an IndexError", err or "")
    err = build("# DualSone 1.1 User Manual\n")
    check(err is not None and "without a version" in err, "manual: a version written into the title is refused (VERSION gives it)", err or "")
    real = (ROOT / "docs/USER_MANUAL.md").read_text()
    for image in (ROOT / "docs/images").glob("*"):
        (tmp / "docs/images").mkdir(parents=True, exist_ok=True)
        (tmp / "docs/images" / image.name).write_bytes(image.read_bytes())
    err = build(real)
    check(err is None and (tmp / "manual.pdf").stat().st_size > 10000, "manual: the real manual builds", err or "")


def report_tests(tmp):
    qa = tmp / "qa"
    (qa / "traces").mkdir(parents=True)
    (qa / "stats").mkdir()
    rows = ["t,slow_loudness,fast_loudness,reference,slow_gr,fast_gr,in_momentary,out_momentary"]
    rows += [f"{i * 0.01:.2f},-20,-18,-20,-1.5,-0.5,-20,-21" for i in range(100)]
    (qa / "traces" / "my-new-song-default.csv").write_text("\n".join(rows) + "\n")
    r = subprocess.run([sys.executable, str(ROOT / "tools/report.py"), str(qa)], capture_output=True, text=True)
    html = (qa / "report.html").read_text() if (qa / "report.html").exists() else ""
    check(r.returncode == 0 and '"title":"my-new-song"' in html, "report: a track it has no name for still gets its charts",
          r.stderr.strip()[-200:])


with tempfile.TemporaryDirectory() as t:
    tmp = Path(t)
    for name, fn in [("render", render_tests), ("licenses", license_tests), ("manual", manual_tests), ("report", report_tests)]:
        if name == "render" and RENDER is None:
            print("SKIP  render: pass the dlc_render path")
            continue
        (tmp / name).mkdir()
        fn(tmp / name)

print(f"\n{'ALL PASSED' if failures == 0 else 'FAILURES'} ({failures} failed)")
sys.exit(1 if failures else 0)
