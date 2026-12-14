"""The co-op scenarios, one after another (tests/scenario.py each). PAL, Novalis.

    python3 tests/run_scenarios.py --sdk SDK [names...]

crate      P2 breaks a bolt crate with the wrench; its bolts reach the shared count (US-14, US-16)
blaster    P2 breaks crates out of P1's view with the Blaster (US-12, US-16)
blastenemy P2 shoots a peckbot dead with the Blaster; the peckbots hurt him (US-12, US-14, US-15)
peckbot    P2 kills a peckbot with the wrench; P1 is untouched (US-13, US-14)
fall       P2 falls out of the world: back beside P1 one health point lower (US-17)
pause      the pause menu is full screen, the split and P2's colour come back after it (US-7, US-9)
ship       a ship flight to Aridia is full screen without P2; he joins again on arrival (US-7, US-18)
vendor     the vendor (Gadgetron's remote one) is full screen, the split comes back after it (US-7)
rope       P1 walks away from P2 on a 6 m rope: it holds him at its length and pulls him along (US-22)
menu       the pause menu's Split Screen page: layout, rope, and its button brings P2 back (US-21)
p1death    P1 dies: the level is made again and P2 joins beside him (US-15)
p2death    peckbots kill P2: P1 is untouched, P2 comes back with full health (US-13, US-15)
wheel      P2 picks the Bomb Glove on his own weapon wheel and throws it; P1 keeps the Blaster (US-27)
p2menu     P2's Start opens the pause menu; controller 2 equips him the Thruster-Pack (US-27)
visibomb   P2 can't fire the Visibomb (its missile would take P1's camera) (US-12, US-19)
recalls    55 manual recalls a second apart: no leak, no crash (stability)
w<item>    P2 fires item <item> (P1 holds it) at a peckbot until it is destroyed (US-12, US-14), e.g.
           w10 Bomb Glove, w11 Devastator, w16 Pyrocitor, w17 Mine Glove, w18 Walloper,
           w19 Tesla Claw, w20 Glove of Doom, w23 RYNO; "weapons" runs those. By name only.
walloper   P2 breaks a crate with the Walloper (a peckbot flies out of its reach) (US-12)
"""
import argparse
from pathlib import Path
import subprocess
import sys

here = Path(__file__).resolve().parent
SWINGS = ";".join(f"{t}-{t + 6}:square" for t in (210, 226, 242, 290, 306, 322, 380, 396, 412))

SCENARIOS = {
    "blaster": [
        "--pad", "140-146:start;190-215:ly=0;" + ";".join(f"{t}-{t + 8}:circle" for t in range(230, 500, 25)),
        "--set", "split-pad-test.give=15",
        "--set", "rac1-splitscreen.debug_p2_place=near:500:4", "--set", "rac1-splitscreen.max_distance=100",
        "--script", "wait 150; shot firing; wait 350; shot after; expect health == 4; expect bolts > 0; end",
        "--want", "P2's shot: 1 owner", "--want", r"debug target: slot \d+ destroyed"],
    "blastenemy": [
        "--pad", "140-146:start;" + ";".join(f"{t}-{t + 8}:circle" for t in range(160, 560, 15)),
        "--set", "split-pad-test.give=15",
        "--set", "rac1-splitscreen.debug_p2_place=near:577:5", "--set", "rac1-splitscreen.max_distance=100",
        "--script", "wait 100; shot firing; wait 300; shot after; end",
        "--want", r"hit: victim \d+ attacker \d+ mask 0x10001", "--want", r"debug target: slot \d+ destroyed"],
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
    "rope": [
        "--pad", "140-146:start", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--set", "rac1-splitscreen.rope_length=6",
        "--script", "wait 30; stick 0 -1 150; shot taut; stick -1 0 150; shot dragged; expect health == 4; end",
        "--want", "player 2 joined at", "--want", "the rope holds player 2",
        *sum((["--want", r"rope: (5\.9[5-9]|6\.0[0-5]) m between them"] for _ in range(6)), []),
        "--never", "distance limit", "--never", r"rope: (6\.[1-9]|[7-9]\.)"],
    "vendor": [
        "--pad", "140-146:start", "--call", "rac1.vendor.open_menu",
        "--script", "wait 200; anyphase; call rac1.vendor.open_menu 0; wait 60; expect phase == 5; shot vendor; "
                    "press triangle 6; wait 60; playonly; wait 60; shot after; end",
        "--want", "player 2 joined at", "--want", "views: split screen on", "--want", "views: split screen on"],
    "ship": [
        "--timeout", "400", "--pad", "140-146:start", "--call", "rac1.ship.travel_to",
        "--script", "wait 200; anyphase; call rac1.ship.travel_to 2; wait 60; expect phase == 4; shot flight; wait 1100; "
                    "playonly; wait 200; expect level == 2; shot arrived; end",
        "--want", "player 2 joined at", "--want", "player 2 hidden for a scene", "--want", "player 2 left: the level was made again",
        "--want", "player 2 joined at", "--want", "views: split screen on"],
    "menu": [
        "--pad", "140-146:start",
        "--script", "wait 200; anyphase; press start 6; wait 40; press up 6; wait 20; press cross 6; wait 40; "
                    + "press down 6; wait 12; " * 5 + "press cross 6; wait 40; shot page; "
                    "press right 6; wait 20; " + "press down 6; wait 12; " * 3 + "press right 6; wait 20; "
                    + "press down 6; wait 12; " * 2 + "shot button; press cross 6; wait 20; "
                    "press triangle 6; wait 30; press triangle 6; wait 30; press start 6; playonly; wait 120; shot after; "
                    "expect health == 4; end",
        "--want", "player 2 joined at", "--want", "pause menu: item 0 set to choice 1",
        "--want", "pause menu: item 3 set to choice", "--want", "pause menu: player 2 called back",
        "--want", "player 2 left: manual recall", "--want", "player 2 joined at", "--want", "each half 640x180"],
    "p1death": [
        "--timeout", "400", "--pad", "140-146:start",
        "--script", "wait 200; hurt 1; wait 70; hurt 1; wait 70; hurt 1; wait 70; hurt 1; anyphase; wait 400; playonly; "
                    "wait 200; expect health == 4; expect level == 1; shot after; end",
        "--want", "player 2 joined at", "--want", "player 2 left: the level was made again", "--want", "player 2 joined at"],
    "p2death": [
        "--timeout", "400", "--pad", "140-146:start",
        "--set", "rac1-splitscreen.debug_p2_place=near:577:3", "--set", "rac1-splitscreen.max_distance=100",
        "--script", "wait 2400; expect health == 4; shot after; end",
        "--want", "P2 hurt in his own update: health 4 -> 3", "--want", "P2 hurt in his own update: health 2 -> 1",
        "--want", "player 2 left: out of health", "--want", "player 2 joined at .* health 4"],
    "walloper": [
        "--pad", "140-146:start;200-212:ly=0;" + ";".join(f"{t}-{t + 8}:circle" for t in range(230, 520, 30)),
        "--set", "split-pad-test.give=18",
        "--set", "rac1-splitscreen.debug_p2_place=near:500", "--set", "rac1-splitscreen.max_distance=100",
        "--script", "wait 280; shot swing; wait 220; shot after; expect bolts > 0; end",
        "--want", "pad fixture: gave item 18", "--want", r"debug target: slot \d+ destroyed"],
    "wheel": [   # US-27: P2's weapon wheel (Triangle and the stick up: slot 0, the Bomb Glove)
        "--pad", "140-146:start;200-250:triangle;215-250:triangle+ly=0;250-262:ly=0;300-306:circle",
        "--set", "split-pad-test.give=15", "--set", "split-pad-test.also=10,11",
        "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--script", "wait 105; shot wheel; wait 60; shot picked; wait 50; shot fired; expect item == 15; end",
        "--want", "the weapon wheel runs for player 2", "--want", "player 2's wheel: slot 0",
        "--want", "selected: P1 15 P2 10", "--want", r"take_ammo .*\(P2\)"],
    "p2menu": [   # US-27: P2's Start opens the pause menu, controller 2 equips the Thruster-Pack
        "--pad", "140-146:start;200-206:start;240-246:down;270-276:cross;320-326:right;350-356:cross;"
                 "390-396:triangle;430-436:start;480-486:cross;488-540:cross",
        "--set", "split-pad-test.give=15", "--set", "split-pad-test.also=3,10", "--set", "split-pad-test.in_menus=true",
        "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--script", "wait 60; anyphase; wait 110; shot menu; wait 80; shot gadgets; wait 80; playonly; wait 50; shot after; "
                    "wait 20; shot hover; expect phase == 3; end",
        "--want", "pause menu opened by player 2", "--want", "player 2's pause menu closed: his item 15, pack 3",
        "--want", "packs: P1 0 P2 3"],
    "visibomb": [
        "--pad", "140-146:start;" + ";".join(f"{t}-{t + 10}:circle" for t in range(160, 400, 20)),
        "--set", "split-pad-test.give=13", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",   # (tests log each ammo spend)
        "--script", "wait 100; press circle 10; wait 200; shot after; expect health == 4; end",
        "--want", "pad fixture: gave item 13", "--want", "player 2 can't fire the Visibomb",
        "--never", r"take_ammo .*\(P2\)"],
    "recalls": [
        "--timeout", "600",
        "--pad", "140-146:start;" + ";".join(f"{200 + i * 70}-{264 + i * 70}:down" for i in range(55)),
        "--script", "wait 4200; expect health == 4; end",
        "--want", "player 2 joined at", *sum((["--want", "manual recall"] for _ in range(55)), [])],
}

# RAC1's item ids (Blaster 15; 8 the wrench).
WEAPONS = {9: "Suck Cannon", 10: "Bomb Glove", 11: "Devastator", 13: "Visibomb", 14: "Taunter",
           16: "Pyrocitor", 17: "Mine Glove", 18: "Walloper", 19: "Tesla Claw", 20: "Glove of Doom",
           21: "Morph-o-Ray", 23: "RYNO", 24: "Drone Device", 25: "Decoy Glove"}
FIRING = [10, 11, 16, 17, 19, 20, 23]


def weapon(item):
    """P2 beside a peckbot (5 m; 2 m for the Pyrocitor and the Tesla Claw, which reach less far), firing for 8 s."""
    away = 2 if item in (16, 19) else 5
    return [
        "--pad", "140-146:start;" + ";".join(f"{t}-{t + 10}:circle" for t in range(160, 640, 20)),
        "--set", f"split-pad-test.give={item}",
        "--set", f"rac1-splitscreen.debug_p2_place=near:577:{away}", "--set", "rac1-splitscreen.max_distance=100",
        "--script", "wait 100; shot firing; wait 420; shot after; end",
        "--want", f"pad fixture: gave item {item}", "--want", r"debug target: slot \d+ destroyed"]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--sdk", required=True)
    ap.add_argument("names", nargs="*", default=[n for n in SCENARIOS if n != "recalls"])
    args = ap.parse_args()
    names = []
    for name in args.names:
        names += [f"w{i}" for i in FIRING] if name == "weapons" else [name]
    for name in names:
        if name.startswith("w") and name[1:].isdigit():
            SCENARIOS[name] = weapon(int(name[1:]))
    failed = []
    for name in names:
        # The rope (US-22) is off but in its own scenario: the others put Player 2 further from
        # Player 1 than its length, and it would pull him away from what he is put beside.
        rope = [] if name == "rope" else ["--set", "rac1-splitscreen.rope_length=0"]
        r = subprocess.run([sys.executable, here / "scenario.py", "--sdk", args.sdk, "--name", name, *rope, *SCENARIOS[name]])
        if r.returncode:
            failed.append(name)
    print("all scenarios passed" if not failed else "FAILED: " + ", ".join(failed))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
