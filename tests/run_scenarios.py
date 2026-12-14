"""The co-op scenarios, one after another (tests/scenario.py each). PAL, Novalis.

    python3 tests/run_scenarios.py --sdk SDK [names...]

crate      P2 breaks a bolt crate with the wrench; its bolts reach the shared count (US-14, US-16)
peckbot    P2 kills a peckbot with the wrench; P1 is untouched (US-13, US-14)
fall       P2 falls out of the world: back beside P1 one health point lower (US-17)
pause      the pause menu is full screen, the split and P2's colour come back after it (US-7, US-9)
recalls    55 manual recalls a second apart: no leak, no crash (stability)
"""
import argparse
from pathlib import Path
import subprocess
import sys

here = Path(__file__).resolve().parent
SWINGS = ";".join(f"{t}-{t + 6}:square" for t in (210, 226, 242, 290, 306, 322, 380, 396, 412))

SCENARIOS = {
    "crate": [
        "--pad", "140-146:start;200-212:ly=0;240-246:square;270-276:square;300-306:square;360-366:square",
        "--set", "rac1-splitscreen.debug_p2_place=near:500", "--set", "rac1-splitscreen.max_distance=100",
        "--script", "wait 280; shot swing; wait 220; shot after; expect bolts > 0; end",
        "--want", "debug place: P2 beside class 500", "--want", r"debug target: slot \d+ destroyed"],
    "peckbot": [
        "--pad", "140-146:start;196-204:ly=0;" + SWINGS,
        "--set", "rac1-splitscreen.debug_p2_place=near:577", "--set", "rac1-splitscreen.max_distance=100",
        "--script", "wait 110; shot fight; wait 300; shot after; expect health == 4; end",
        "--want", "debug place: P2 beside class 577", "--want", r"debug target: slot \d+ destroyed"],
    "fall": [
        "--pad", "140-146:start", "--set", "rac1-splitscreen.debug_p2_place=below:12",
        "--script", "wait 300; shot back; expect health == 4; expect level == 1; end",
        "--want", "player 2 joined at .* health 4", "--want", "player 2 left: fell out of the world",
        "--want", "player 2 joined at .* health 3", "--never", "distance limit"],
    "pause": [
        "--pad", "140-146:start",
        "--script", "wait 200; shot split; anyphase; press start 6; wait 40; shot pause; press start 6; "
                    "playonly; wait 10; shot resumed; wait 200; shot later; expect health == 4; end",
        "--want", "player 2 joined at"],
    "recalls": [
        "--timeout", "600",
        "--pad", "140-146:start;" + ";".join(f"{200 + i * 70}-{264 + i * 70}:down" for i in range(55)),
        "--script", "wait 4200; expect health == 4; end",
        "--want", "player 2 joined at", *sum((["--want", "manual recall"] for _ in range(55)), [])],
}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--sdk", required=True)
    ap.add_argument("names", nargs="*", default=[n for n in SCENARIOS if n != "recalls"])
    args = ap.parse_args()
    failed = []
    for name in args.names:
        r = subprocess.run([sys.executable, here / "scenario.py", "--sdk", args.sdk, "--name", name, *SCENARIOS[name]])
        if r.returncode:
            failed.append(name)
    print("all scenarios passed" if not failed else "FAILED: " + ", ".join(failed))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
