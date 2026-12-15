"""Run one scripted co-op scenario: the release mod, the pad-2 fixture playing controller 2, and the
OpenRAC modding test driver playing controller 1, with a scratch card.

    python3 tests/scenario.py --sdk SDK --name crate --level 1 \
        --pad "140-146:start;300-306:square" --set rac1-splitscreen.debug_p2_place=near:500 \
        --script "wait 600; shot after; end" --want "debug target: slot \\d+ destroyed"

--want: log lines (regular expressions) that must appear, in order. --never: lines that must not.
Exit status 0 when the driver passed and every --want / --never held.
"""
import argparse
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--sdk", type=Path, required=True)
    ap.add_argument("--driver", type=Path, default=Path.home() / ".claude/skills/openrac-modding/scripts/play_test.py")
    ap.add_argument("--name", default="scenario")
    ap.add_argument("--level", default="1")
    ap.add_argument("--pad", default="", help="controller 2's script (tests/pad2/pad.cpp)")
    ap.add_argument("--set", action="append", default=[], help="ID.KEY=VALUE, as play_test.py")
    ap.add_argument("--script", required=True, help="the driver's script for controller 1")
    ap.add_argument("--want", action="append", default=[])
    ap.add_argument("--never", action="append", default=[])
    ap.add_argument("--timeout", default="240")
    ap.add_argument("--call", action="append", default=[], help="a hook id the driver's call step may call")
    args = ap.parse_args()

    build = root / "build"
    fixture = build / "pad-fixture"
    sdk = args.sdk.resolve()
    subprocess.run(["cmake", "-S", root / "tests/pad2", "-B", fixture, f"-DOPENRAC_SDK={sdk}"], check=True,
                   stdout=subprocess.DEVNULL)
    subprocess.run(["cmake", "--build", fixture], check=True, stdout=subprocess.DEVNULL)
    out = Path(tempfile.mkdtemp(prefix=f"{args.name}-", dir=build)) / "run"
    cmd = [sys.executable, root / "tests/run_driver.py", args.driver, fixture / "package/split_pad_test",
           Path(os.environ.get("SPLIT_PACKAGE", build / "package/rac1_splitscreen")), "--sdk", sdk, "--out", out, "--level", args.level,
           "--timeout", args.timeout, "--script", args.script]
    if args.pad:
        cmd += ["--set", f"split-pad-test.script={args.pad}"]
    for s in args.set:
        cmd += ["--set", s]
    for c in args.call:
        cmd += ["--call", c]
    driver = subprocess.run(cmd, capture_output=True, text=True)
    log = (out / "game.log").read_text(errors="replace") if (out / "game.log").exists() else ""
    failures = []
    if driver.returncode:
        failures.append("the driver failed: " + " | ".join(l for l in driver.stdout.splitlines() if "RESULT" in l))
    if "Crash report:" in log:
        failures.append("the game crashed")
    rest = log
    for want in args.want:
        m = re.search(want, rest)
        if not m:
            failures.append(f"missing (in order): {want!r}")
            continue
        rest = rest[m.end():]
    for never in args.never:
        m = re.search(never, log)
        if m:
            failures.append(f"unwanted: {m.group(0)!r}")
    mine = [l.split("] ", 2)[-1] for l in log.splitlines() if "[mod rac1-splitscreen]" in l or "TD EXPECT" in l]
    print(f"== {args.name}: {out}")
    for line in mine:
        if not re.match(r"(tick \d+ P1|p2 tick|anim \d+)", line):
            print("  " + line[:200])
    for f in failures:
        print("FAIL " + f)
    print("PASS" if not failures else "FAILED")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
