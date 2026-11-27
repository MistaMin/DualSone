#!/usr/bin/env python3
"""Tests for tools/build_user_manual.py (the PDF manual).

    python3 tests/tools_tests.py

Everything is written inside a temporary folder that is removed afterwards; the repository is only read.
"""
import importlib.util
import sys
import tempfile
from pathlib import Path

sys.dont_write_bytecode = True   # importing the tools must not leave __pycache__ in tools/

ROOT = Path(__file__).resolve().parents[1]
failures = 0


def check(ok, name, detail=""):
    global failures
    print(("PASS  " if ok else "FAIL  ") + name + (f"  -- {detail}" if detail else ""))
    failures += 0 if ok else 1


def load(name):
    spec = importlib.util.spec_from_file_location(name, ROOT / "tools" / f"{name}.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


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
    check(err is not None and "without a version" in err, "manual: a version written into the title is refused (Cargo.toml gives it)", err or "")
    real = (ROOT / "docs/USER_MANUAL.md").read_text()
    for image in (ROOT / "docs/images").glob("*"):
        (tmp / "docs/images").mkdir(parents=True, exist_ok=True)
        (tmp / "docs/images" / image.name).write_bytes(image.read_bytes())
    err = build(real)
    check(err is None and (tmp / "manual.pdf").stat().st_size > 10000, "manual: the real manual builds", err or "")


with tempfile.TemporaryDirectory() as t:
    (Path(t) / "manual").mkdir()
    manual_tests(Path(t) / "manual")

print(f"\n{'ALL PASSED' if failures == 0 else 'FAILURES'} ({failures} failed)")
sys.exit(1 if failures else 0)
