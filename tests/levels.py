"""Player 2 in every level (US-25): a new game in each level, P2 joins and plays the built-in demo
(walks a square, jumps, swings the wrench, turns his camera) for 15 seconds.

    python3 tests/levels.py --sdk SDK [levels...]      # default: 0..18

Each level passes when P2 joined and moved at least 3 m (or, where P1 starts as someone else than
Ratchet, P2 waits), the game did not crash and P1 kept his health. The table also lists the words of
P1's moby that P2's update wrote and the mod moved to P2's. The table at the
end shows each level's camera yaw address, head-look chain and the enemies that targeted P2.
"""
import argparse
import math
from pathlib import Path
import re
import subprocess
import sys

here = Path(__file__).resolve().parent
root = here.parent
NAMES = ["Veldin", "Novalis", "Aridia", "Kerwan", "Eudora", "Rilgar", "Blarg Station", "Umbris", "Batalia",
         "Gaspar", "Orxon", "Pokitaru", "Hoven", "Gemlik Base", "Oltanis", "Quartu", "Kalebo III",
         "Drek's Fleet", "Veldin (return)"]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--sdk", required=True)
    ap.add_argument("levels", nargs="*", type=int, default=list(range(19)))
    args = ap.parse_args()
    rows, failed = [], []
    for level in args.levels:
        r = subprocess.run([sys.executable, here / "scenario.py", "--sdk", args.sdk, "--name", f"level{level}",
                            "--level", str(level), "--timeout", "300", "--pad", "140-146:start",
                            "--set", "rac1-splitscreen.debug_p2_demo=true", "--set", "rac1-splitscreen.rope_length=0",
                            "--script", "wait 1000; expect health == 4; shot level; end",
                            "--want", "player 2 (joined at|waits)"],
                           capture_output=True, text=True)
        out = r.stdout
        run = re.search(r"^== \S+: (.*)$", out, re.M)
        log = (Path(run.group(1)) / "game.log").read_text(errors="replace") if run else ""
        p2 = [tuple(map(float, m.groups())) for m in re.finditer(r"\| P2 (-?[\d.]+),(-?[\d.]+),(-?[\d.]+) state", log)]
        moved = max((math.dist(p2[0], q) for q in p2), default=0.0)
        yaw = re.search(r"game's (0x[0-9a-f]+)", log)
        chain = re.search(r"head-look: Player 2's chain of (\d+)", log)
        enemies = sorted(set(re.findall(r"P2 targeted by class (\d+)", log)))
        waits = "player 2 waits" in log and "player 2 joined at" not in log   # P1 is not Ratchet here
        ok = r.returncode == 0 and (moved >= 3.0 or waits)
        if not ok:
            failed.append(level)
        hero = re.search(r"join: hero moby \d+ slot \d+ class (\d+)", log)
        strays = sorted(set(re.findall(r"wrote P1's moby (\+0x[0-9A-F]+)", log)))
        rows.append(f"{level:2} {NAMES[level]:16} {'PASS' if ok else 'FAIL'}  {'P2 waits (P1 not Ratchet)' if waits else f'moved {moved:5.1f} m'}  hero class {hero.group(1) if hero else '-'}  P1 moby kept {','.join(strays) or '-'}  yaw {yaw.group(1) if yaw else '-':9}"
                     f" chain {chain.group(1) if chain else '-':3} targeted by {','.join(enemies) or '-'}"
                     + ("" if r.returncode == 0 else "  | " + " | ".join(l for l in out.splitlines() if l.startswith("FAIL"))))
        print(rows[-1], flush=True)
        print("   ", run.group(1) if run else "(no run)", flush=True)
    print("\n".join(rows))
    print("all levels passed" if not failed else "FAILED: " + ", ".join(map(str, failed)))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
