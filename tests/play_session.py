"""Run a scripted co-op session against the built release mod and a scratch card."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--sdk", type=Path, required=True)
parser.add_argument("--driver", type=Path, default=Path.home()/".claude/skills/openrac-modding/scripts/play_test.py")
parser.add_argument("--layout", choices=["side_by_side", "top_bottom"], default="side_by_side")
parser.add_argument("--travel", action="store_true")
args = parser.parse_args()
build = root / "build"
fixture = build / "pad-fixture"
sdk = args.sdk.resolve()
subprocess.run(["cmake", "-S", root/"tests/pad2", "-B", fixture, f"-DOPENRAC_SDK={sdk}"], check=True)
subprocess.run(["cmake", "--build", fixture], check=True)
out = Path(tempfile.mkdtemp(prefix="session-", dir=build)) / "run"
script = ("wait 85; hurt 1; bolts 123; wait 30; expect health == 3; shot joined; "
          "wait 90; expect bolts == 123; shot recalled; wait 165; shot solo; "
          "wait 90; expect health == 3; shot rejoined; ")
events = ["player 2 joined at", "player 2 left: manual recall", "player 2 joined at",
          "player 2 left: Select held", "player 2 joined at"]
if args.travel:
    script += "travel 2; wait 240; expect level == 2; shot arrival; "
    events.extend(["player 2 left: the level was made again", "player 2 joined at"])
events.append("TD END script")
subprocess.run([sys.executable, root/"tests/run_driver.py", args.driver, fixture/"package/split_pad_test",
                build/"package/rac1_splitscreen", "--sdk", sdk, "--out", out,
                "--set", f"rac1-splitscreen.layout={args.layout}", "--script", script+"end"], check=True)
log = (out/"game.log").read_text(errors="replace")
if "Crash report:" in log or "TD FAIL" in log:
    sys.exit(f"Game or driver failure in {out}")
for event in events:
    _, found, log = log.partition(event)
    if not found:
        sys.exit(f"Missing event {event!r} in {out}")
print(f"Co-op session passed. Screenshots in {out/'shots'}")
