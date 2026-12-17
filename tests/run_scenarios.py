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
rope       6 m springy rope: P1 walks off dragging P2, it settles; P2 runs out past it and is drawn back (US-22, US-26)
menu       the pause menu's Split Screen page: layout, rope, and its button brings P2 back (US-21)
p1death    P1 dies while P2 is up: down 5 s with a countdown, back beside P2, no reload (US-34/35)
p2death    peckbots kill P2: hidden 5 s, back beside P1 with full health, the split stays (US-13, US-34)
wheel      P2 picks the Bomb Glove on his own weapon wheel and throws it; P1 keeps the Blaster (US-27)
p2menu     P2's Start opens the pause menu; controller 2 equips him the Thruster-Pack (US-27)
keep       P2's own weapon and pack survive a ship flight to Aridia (US-30)
nanotech   P2 joins hurt, breaks a nanotech crate and is healed (US-29)
ammocrate  P2 takes bolts from a crate, and ammo from an ammo crate into the shared count (US-29)
gold       P2 takes a gold bolt 76 m from P1 (US-29)
hud*       the HUD in both layouts: wheel, puzzle, air, messages, 5 and 8 cells, the Wrench; look at the shots (BUG-24)
upgrade    A nanotech upgrade (P1 raised to 5) gives P2 the same extra point (US-29)
bothswitch Both switch weapons (P2 on his wheel, P1 his own), both fire their own (BUG-1)
diffmine   P2's Mine Glove kills while P1 holds the Blaster (BUG-1)
p2double   P2's double Triangle switches only his weapon (BUG-4)
p1double   P1's double Triangle switches only his (BUG-4)
p1cam      P1 turns his camera, P2's stays (BUG-5; the latch itself needs a real pad)
p2moves    P2 jumps, double jumps, crouches, high and long jumps, flips, swings, slams, comet strikes (US-40)
p1turn     P1 turns: P2's half is placed for the port's own moment between ticks (BUG-5)
p2cam      P2's right stick turns his camera, the game's own run for him; P1's stays (US-39)
p2fps      P2 holds L1: first person in his half (the follow camera in his hero's mode 81), then back (BUG-11)
p2flames   P2's Thruster-Pack flames stay while he glides (BUG-2; look at shots glide*)
p2ammo     Each half shows its own player's weapon and ammo (BUG-3; look at shot panels)
p2ammowrench P1 holds the Wrench: P2's half still shows his ammo panel (BUG-12)
p2aim      P2 in first person fires where he looks (BUG-14)
p2trespasser P2 uses a Trespasser lock: his puzzle, camera, half and controls (BUG-13)
p1trespasser P1's Trespasser puzzle stays in his half (BUG-13)
p2lock     P2 solves Eudora's Trespasser lock and opens it; p1lock: P1 the same
p2crank    P2 turns Novalis's bolt crank and opens its door (BUG-18)
p1crank    P1 at the same crank with the same input (BUG-18 control)
p2detector P2 digs Aridia's buried bolts with the Metal Detector; p1detector: P1 the same
p2sea      P2 can't dive in Rilgar's sea, like P1 (BUG-21); p1sea: P1 the same
p2grind    P2 grinds Kalebo III's long rail with the Grindboots; p1grind: P1 the same
p2ledge    P2 grabs a ledge on Eudora, shimmies both ways and climbs up; p1ledge: P1 the same
p2hydro    P2 dives on Pokitaru and uses the Hydro-Pack; p1hydro: P1 the same
p2air      P2's air meter shows his air in his half, and he drowns as P1 does (BUG-22); p1air: P1's
p2persuader P2 buys at half price with the Persuader and holds what he bought (BUG-23); p1persuader: P1
p2pit      P2 falls into a pit on his last health: his half stays above ground (BUG-17)
idle1m     Max distance 1 m: both stand still 6 s, P2 is not recalled (BUG-15)
walk1m     Max distance 1 m: P1 walks off, P2 is recalled (BUG-15)
limits     a 5 m rope and a 9 m limit show as 5 m and 9 m on the pause page, and step on from there (BUG-16)
rejoin     the leave notice goes when P2 rejoins, and by itself after a leave (BUG-20)
p1pit      P1 falls out of the world while P2 is up: back beside P2 after 5 s (US-34)
bothdown   P2 down, then P1 dies: the game's death (US-34)
bothdown2  P1 down, then P2 down: both to the checkpoint (US-34)
p1wheel    P1's wheel opens in his own half, the split stays; back from the pause menu (US-33)
swing      P2 swings on a Swingshot versatarget (US-28)
swingjoin  P2 returns while P1 jumps with the Swingshot: waits for P1 to land, no crash
holo       P2 puts the Hologuise on and takes it off by switching weapon: his own moby again (BUG-10)
holop1     P1 puts the Hologuise on: P2 stays (BUG-10)
p2elevator P2 alone rides Novalis's elevator down (BUG-7)
p2lift     P2 alone starts Oltanis's elevator and rides it up; P1 stays put (BUG-7)
p2switch   P2 alone presses an Oltanis step-on switch (BUG-7)
p2platform P2 alone rides an Oltanis moving platform (BUG-7)
clank      Orxon's start as Clank: P2 waits, Clank plays as without the mod (US-38)
giant      Quartu: P1 is Giant Clank (P2 waits), then small again: P2 joins again (US-38)
jet        Gemlik Base: P1 flies the ship's section full screen, P2 waits (US-38)
hover      Rilgar's hoverboard race full screen, P2 waits (US-38)
visibomb   P2 can't fire the Visibomb (its missile would take P1's camera) (US-12, US-19)
recalls    55 manual recalls a second apart: no leak, no crash (stability)
w<item>    P2 fires item <item> (P1 holds it) at a peckbot until it is destroyed (US-12, US-14), e.g.
           w10 Bomb Glove, w11 Devastator, w16 Pyrocitor, w17 Mine Glove, w18 Walloper,
           w19 Tesla Claw, w20 Glove of Doom, w23 RYNO; "weapons" runs those. By name only.
more       w9 Suck Cannon, w14 Taunter, w21 Morph-o-Ray, w24 Drone Device, w25 Decoy Glove (US-40)
walloper   P2 breaks a crate with the Walloper (a peckbot flies out of its reach) (US-12)
"""
import argparse
from pathlib import Path
import subprocess
import sys

here = Path(__file__).resolve().parent
SWINGS = ";".join(f"{t}-{t + 6}:square" for t in (210, 226, 242, 290, 306, 322, 380, 396, 412))

# US-40: every move, from tick `at` on (ticks of the fixture's): jump, double jump, crouch, high
# jump, long jump, side flips both ways, wrench combo, wrench slam, comet strike.
MOVES = [(0, 4, "cross"), (60, 64, "cross"), (72, 76, "cross"), (130, 180, "r1"), (220, 260, "r1"), (240, 244, "r1+cross"),
         (320, 324, "square"), (334, 338, "square"), (348, 352, "square"), (400, 404, "cross"), (412, 416, "square"),
         (460, 500, "r1"), (480, 484, "r1+square"), (560, 600, "l1"),
         (660, 720, "l2"), (680, 720, "l2+lx=0"), (690, 694, "l2+lx=0+cross"),
         (780, 840, "r2"), (800, 840, "r2+lx=255"), (810, 814, "r2+lx=255+cross"),
         (900, 960, "ly=0"), (940, 956, "ly=0+r1"), (946, 950, "ly=0+r1+cross")]
# The move states they go through, in order (measured with P1, the game's own, PAL Novalis):
# jump, double jump, crouch, crouch jump, wrench combo, slam, comet strike, look (L1, L2), R2's
# crouch and its jump, the run and the long jump.
MOVE_STATES = [7, 14, 4, 7, 19, 7, 20, 4, 21, 1, 1, 4, 11, 2, 4, 7]


def crank_turns(start, quarters=56, each=20):
    """BUG-18: Square at the crank, then the left stick round and round (a quarter turn each `each` ticks)."""
    sides = ("lx=255", "ly=255", "lx=0", "ly=0")
    return ";".join(f"{start + 85 + q * each}-{start + 85 + (q + 1) * each}:{sides[q % 4]}" for q in range(quarters))


# Eudora's Trespasser lock solved from its start (5, 4, 7): Circle, then 16 ticks apart 5 right, down,
# 4 right, down, 5 left (p2lock, p1lock).
LOCK_SOLVE = ("340-360:circle;460-464:right;476-480:right;492-496:right;508-512:right;524-528:right;540-544:down;"
              "556-560:right;572-576:right;588-592:right;604-608:right;620-624:down;636-640:left;652-656:left;"
              "668-672:left;684-688:left;700-704:left")


def moves(at):
    return ";".join(f"{at + a}-{at + b}:{t}" for a, b, t in MOVES)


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
    "rope": [   # US-22, springy since US-26 (6 m rope, medium): P1 walks off, stops; P2 runs out, lets go
        "--pad", "140-146:start;520-640:ly=0", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--set", "rac1-splitscreen.rope_length=6",
        "--script", "wait 30; stick 0 -1 150; shot dragged; wait 150; shot settled; wait 180; shot leaning; wait 150; "
                    "shot back; expect health == 4; end",
        "--want", "player 2 joined at", "--want", "the rope pulls them together",
        "--want", r"rope: (6\.[5-9]|[7-9]\.)\d* m between them",      # P1 walking off stretches it
        "--want", r"rope: (5\.9[5-9]|6\.0\d) m between them",           # and it settles at its length
        "--want", r"rope: (6\.[5-9]|[7-9]\.)\d* m between them",      # P2 running out leans past it
        "--want", r"rope: (5\.9[5-9]|6\.0\d) m between them",           # and is drawn back
        "--never", "distance limit", "--never", r"rope: (1\d|[2-9]\d)\.\d+ m"],
    "vendor": [   # US-7: P1 at the vendor presses Triangle: full screen, then the split comes back
        # (the driver's call of rac1.vendor.open_menu found no free void(u32) pass-through since the
        # mod took rac1.camera.follow.apply_overrides: P1 opens it as a player does)
        "--pad", "140-146:start", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--set", "rac1-splitscreen.debug_p1_place=near:11",
        "--script", "wait 240; anyphase; press triangle 6; wait 60; expect phase == 5; shot vendor; "
                    "press triangle 6; wait 60; playonly; wait 60; shot after; end",
        "--want", "player 2 joined at", "--want", "views: split screen on", "--want", "views: split screen on"],
    "ship": [
        "--timeout", "400", "--pad", "140-146:start", "--set", "rac1-splitscreen.debug_travel=2:60",
        "--script", "anyphase; wait 300; expect phase == 4; shot flight; wait 1100; "
                    "playonly; wait 200; expect level == 2; shot arrived; end",
        "--want", "player 2 joined at", "--want", "player 2 hidden for a scene", "--want", "player 2 left: the level was made again",
        "--want", "player 2 joined at", "--want", "views: split screen on"],
    "menu": [
        "--pad", "140-146:start",
        "--script", "wait 200; anyphase; press start 6; wait 40; press up 6; wait 20; press cross 6; wait 40; "
                    + "press down 6; wait 12; " * 5 + "press cross 6; wait 40; shot page; "
                    "press right 6; wait 20; " + "press down 6; wait 12; " * 3 + "press right 6; wait 20; "
                    "press down 6; wait 12; press right 6; wait 20; "
                    + "press down 6; wait 12; " * 2 + "shot button; press cross 6; wait 20; "
                    "press triangle 6; wait 30; press triangle 6; wait 30; press start 6; playonly; wait 120; shot after; "
                    "expect health == 4; end",
        "--want", "player 2 joined at", "--want", "pause menu: item 0 set to choice 1",
        "--want", "pause menu: item 3 set to choice", "--want", "pause menu: item 4 set to choice 2",
        "--want", "pause menu: player 2 called back",
        "--want", "player 2 left: manual recall", "--want", "player 2 joined at", "--want", "each half 640x180"],
    "p1death": [   # US-34/35: P1's last hit while P2 is up: no level reload, a countdown, back beside P2 after 5 s
        "--timeout", "500", "--pad", "140-146:start", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--script", "wait 200; hurt 1; wait 70; hurt 1; wait 70; hurt 1; wait 70; hurt 1; anyphase; wait 120; shot down; "
                    "wait 260; playonly; shot back; wait 60; expect health == 4; expect level == 1; end",
        "--want", "player 2 joined at", "--want", "player 1's death is held while player 2 is up",
        "--want", "player 1 is down: back beside player 2 in 5 seconds", "--want", "player 1 back beside player 2",
        "--want", "player 1's health back to 4", "--never", "the level was made again"],
    "p2death": [   # US-34: the peckbots take P2's last health point: hidden 5 s, back beside P1, the split stays
        "--timeout", "500", "--pad", "140-146:start",
        "--set", "rac1-splitscreen.debug_p2_place=near:577:3", "--set", "rac1-splitscreen.max_distance=100",
        "--script", "wait 2400; expect health == 4; shot after; end",
        "--want", "P2 hurt in his own update: health 4 -> 3", "--want", "P2 hurt in his own update: health 2 -> 1",
        "--want", "player 2 is down: back beside player 1 in 5 seconds", "--want", "player 2 hidden while down",
        "--want", "player 2 left: back beside player 1", "--want", "player 2 joined at .* health 4",
        "--never", "out of health"],
    "p1pit": [   # US-34: P1 falls out of the world while P2 is up: out 5 s (hidden, a countdown), back beside P2
        "--timeout", "500", "--pad", "140-146:start", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--set", "rac1-splitscreen.debug_p1_place=below:20",
        "--script", "anyphase; wait 260; shot out; wait 400; playonly; wait 60; stick 0 1 40; wait 30; shot later; "
                    "expect health == 4; end",
        "--want", "player 1 fell out of the world: back beside player 2 in 5 seconds",
        "--want", "player 1 back beside player 2, health 4", "--never", "distance limit", "--never", "not hidden",
        "--never", "could not be shown", "--never", "the level was made again"],
    "bothdown": [   # US-34: P2 down, then P1's last hit: the game's own death, P2 joins again
        "--timeout", "500", "--pad", "140-146:start", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--set", "rac1-splitscreen.debug_p1_health=1", "--set", "rac1-splitscreen.debug_p2_kill=300",
        "--script", "wait 250; hurt 1; anyphase; wait 400; playonly; wait 100; end",
        "--want", "player 1's death is held while player 2 is up", "--want", "player 2 is down",
        "--want", "player 2 left: the level was made again", "--want", "player 2 joined at .* health 4",
        "--never", "player 1 is down"],
    "fovzero": [   # BUG-8 control: P2's half with the game's field of view (angles all zero)
        "--timeout", "400", "--pad", "140-146:start", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--script", "wait 300; shot fov; end",
        "--want", "the game's vertical tangent 0.488", "--never", "player 2's half keeps its own"],
    "fovown": [   # BUG-8: P2's half given the game's own field of view itself: the same picture
        "--timeout", "400", "--pad", "140-146:start", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--set", "rac1-splitscreen.debug_own_fov=true",
        "--script", "wait 300; shot fov; end",
        "--want", "the game's vertical tangent 0.488"],
    "descent": [   # BUG-9: P1's death descent (Orxon's pits): held as a death on his feet, back beside P2
        "--timeout", "600", "--pad", "140-146:start", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--set", "rac1-splitscreen.debug_p1_state=0x7C:250",
        "--script", "wait 250; anyphase; wait 500; playonly; expect level == 1; expect health > 0; end",
        "--want", "debug: player 1 into state 0x7C",
        "--want", "player 1's death in state 0x7C held as one on his feet",
        "--want", "player 1 is down: back beside player 2", "--want", "player 1 back beside player 2",
        "--want", "player 1's health back to",
        "--never", "the level was made again", "--never", "both players are down"],
    "descentalone": [   # BUG-9 control: P2 down first, then P1's death descent is the game's own
        "--timeout", "600", "--pad", "140-146:start", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--set", "rac1-splitscreen.debug_p2_kill=200", "--set", "rac1-splitscreen.debug_p1_state=0x7C:260",
        "--script", "wait 250; anyphase; wait 120; expect state == 124; end",
        "--want", "player 2 is down", "--want", "debug: player 1 into state 0x7C",
        "--never", "held as one on his feet"],
    "bothdown2": [   # US-34: P1 down, then P2 down: both back to the checkpoint, P2 joins again
        "--timeout", "500", "--pad", "140-146:start", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--set", "rac1-splitscreen.debug_p1_health=1", "--set", "rac1-splitscreen.debug_p2_kill=480",
        "--script", "wait 250; hurt 1; anyphase; wait 500; playonly; wait 100; end",
        "--want", "player 1 is down", "--want", "both players are down: back to the checkpoint",
        "--want", "player 2 left: the level was made again", "--want", "player 2 joined at .* health 4"],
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
        "--want", "the weapon wheel runs for player 2", "--want", "the weapon wheel shows in player 2's half",
        "--want", "player 2's wheel: slot 0",
        "--want", "selected: P1 15 P2 10", "--want", r"take_ammo .*\(P2\)"],
    "bothswitch": [   # BUG-1: P2 picks the Bomb Glove on his wheel, P1 switches to the Devastator; both fire
        "--pad", "140-146:start;200-250:triangle;215-250:triangle+ly=0;250-262:ly=0;330-336:circle;400-406:circle;470-476:circle",
        "--set", "split-pad-test.give=15", "--set", "split-pad-test.also=10,11",
        "--set", "rac1-splitscreen.debug_p2_place=ahead:3", "--set", "rac1-splitscreen.debug_p1_item=11",
        "--script", "wait 240; press circle 6; wait 60; press circle 6; wait 60; shot both; end",
        "--want", "selected: P1 15 P2 10", "--want", "selected: P1 11 P2 10",
        "--want", r"take_ammo .*\(P2\)", "--want", "P2 made class 121", "--want", r"take_ammo .*\(P1\)"],
    "diffmine": [   # BUG-1: P2's Mine Glove kills a peckbot while P1 holds the Blaster (his mines in hand read the hero)
        "--pad", "140-146:start;300-310:circle;320-330:circle;340-350:circle;360-370:circle;380-390:circle;400-410:circle;420-430:circle;440-450:circle;460-470:circle;480-490:circle;500-510:circle;520-530:circle;540-550:circle;560-570:circle;580-590:circle;600-610:circle;620-630:circle;640-650:circle;660-670:circle;680-690:circle;700-710:circle;720-730:circle;740-750:circle;760-770:circle;780-790:circle;800-810:circle;820-830:circle;840-850:circle;860-870:circle;880-890:circle;900-910:circle;920-930:circle;940-950:circle;960-970:circle;980-990:circle;1000-1010:circle;1020-1030:circle;1040-1050:circle;1060-1070:circle;1080-1090:circle",
        "--set", "split-pad-test.give=17", "--set", "split-pad-test.also=15", "--set", "rac1-splitscreen.debug_p1_item=15",
        "--set", "rac1-splitscreen.debug_p2_place=near:577:5", "--set", "rac1-splitscreen.max_distance=100",
        "--script", "wait 200; shot firing; wait 700; shot after; end",
        "--want", "selected: P1 15 P2 17", "--want", r"debug target: slot \d+ destroyed"],
    "p2double": [   # BUG-4: P2 picks the Bomb Glove, then taps Triangle twice: back to his Blaster; P1 keeps his
        "--pad", "140-146:start;200-250:triangle;215-250:triangle+ly=0;250-262:ly=0;400-404:triangle;410-414:triangle",
        "--set", "split-pad-test.give=15", "--set", "split-pad-test.also=10,11",
        "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--script", "wait 400; end",
        "--want", "selected: P1 15 P2 10", "--want", "selected: P1 15 P2 15", "--never", "selected: P1 10"],
    "p1double": [   # BUG-4: P1's own double Triangle still switches him to his last weapon, not P2
        "--pad", "140-146:start", "--set", "split-pad-test.give=15", "--set", "split-pad-test.also=10,11",
        "--set", "rac1-splitscreen.debug_p2_place=ahead:3", "--set", "rac1-splitscreen.debug_p1_item=10",
        "--script", "wait 200; press triangle 4; wait 6; press triangle 4; wait 60; end",
        "--want", "selected: P1 10 P2 15", "--want", "selected: P1 15 P2 15", "--never", "selected: P1 15 P2 10"],
    "p1cam": [   # BUG-5: P1 turns his camera; P2's stays; the port's late camera latch is held while split
        "--pad", "140-146:start", "--set", "split-pad-test.give=15", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--script", "wait 100; rstick 1 0 60; wait 60; end",
        "--want", "the port's camera latch is held", "--want", r"P1 yaw 2\.[3-9]", "--never", r"P2 yaw (?!1\.987)"],
    "p2moves": [   # US-40: P2 does every move, then P1 the same: the same move states in the same order
        "--pad", "140-146:start;" + moves(200), "--set", "split-pad-test.script1=" + moves(1300),
        "--set", "rac1-splitscreen.debug_p2_place=ahead:6",
        "--script", "wait 2400; end",
        *[a for who in ("P2", "P1") for n in MOVE_STATES for a in ("--want", f"{who} state {n} ")]],
    "p1turn": [   # BUG-5: P1 turns: the frame's place between ticks the mod places P2's half for is the port's
        "--pad", "140-146:start", "--set", "split-pad-test.give=15", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--script", "wait 100; rstick 1 0 400; rstick -0.6 0 400; wait 30; end",
        "--want", r"alpha: 120 frames, the mod's place between ticks off the port's by -?0\.00\d on average, 0\.00\d apart, at most 0\.0[0-4]\d",
        "--want", r"alpha: 120 frames, the mod's place between ticks off the port's by -?0\.00\d on average, 0\.00\d apart, at most 0\.0[0-4]\d",
        "--never", r"alpha: .* apart (0\.[3-9]|1)", "--never", r"P2 yaw (?!1\.987)"],
    "p2cam": [   # US-39: P2's right stick turns his camera (the game's own, run for him); P1's stays
        "--pad", "140-146:start;300-360:rx=255;420-450:ry=0",
        "--set", "split-pad-test.give=15", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--script", "wait 150; shot before; wait 220; shot turned; end",
        "--want", "player 2's camera is the game's camera 0 now", "--want", r"P1 yaw 1\.987 P2 yaw (?!1\.987)",
        "--never", r"P1 yaw (?!1\.987)", "--never", "keeps the mod's camera"],
    "p2fps": [   # BUG-11: L1 is first person (the game's camera 4) for each player on his own, P2 turns in it
        "--pad", "140-146:start;300-420:l1;350-380:l1+rx=255",
        "--set", "split-pad-test.give=15", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--script", "wait 220; shot p2fps; wait 150; press l1 90; shot p1fps; wait 60; end",
        "--want", "player 2's camera is the game's camera 0 now", "--want", "player 2's camera is the game's camera 4 now",
        "--want", "player 2 looks in first person", "--want", r"reticle shows at tick \d+: first person P1 0 P2 1",
        "--want", r"P1's camera 0 P2's 4, P2's eye 1\.5\d from him, P1's 5\.0\d",
        "--want", "player 2's camera is the game's camera 0 now",
        "--want", "player 2 looks from behind again", "--want", "player 1 looks in first person",
        "--want", r"reticle shows at tick \d+: first person P1 1 P2 0",
        "--want", r"P1's camera 4 P2's 0, P2's eye [45]\.\d\d from him, P1's 1\.5\d",
        "--never", r"P1's camera 4 P2's 4", "--never", "keeps the mod's camera"],
    "p2flames": [   # BUG-2: P2 takes the Thruster-Pack and glides: his two flames stay and are drawn
        "--pad", "140-146:start;500-506:cross;512-620:cross",
        "--set", "split-pad-test.give=15", "--set", "split-pad-test.also=3", "--set", "rac1-splitscreen.debug_p2_pack=3",
        "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--script", "wait 369; shot glide; wait 12; shot glide2; end",
        "--want", "player 2 asks for pack 3", "--want", "Thruster-Pack flame .* updates with his state",
        "--want", "Thruster-Pack flames alive: 2 tick", "--want", "P2 state 14 at", "--never", "Thruster-Pack flames alive: [01] tick"],
    "p2ammo": [   # BUG-3: P1 switches to the Bomb Glove, P2 keeps the Blaster: each half shows its own panel
        "--pad", "140-146:start", "--set", "split-pad-test.give=15", "--set", "split-pad-test.also=10",
        "--set", "rac1-splitscreen.debug_p2_place=ahead:3", "--set", "rac1-splitscreen.debug_p1_item=10",
        "--script", "wait 330; shot panels; end",
        "--want", r"player 2's ammo panel in HUD slot \d+",
        "--want", r"player 2's ammo panel shows item 15: \d+ of \d+, P1 holds item 10", "--want", "selected: P1 10 P2 15",
        "--never", "refused its offset"],
    "p2aim": [   # BUG-14: P2 in first person turns away from P1's view and fires: the bolts fly where he looks
        "--pad", "140-146:start;300-470:l1;330-370:l1+rx=255;" + ";".join(f"{t}-{t + 6}:l1+circle" for t in range(400, 470, 20)),
        "--set", "split-pad-test.give=15", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--script", "wait 380; shot p2aim; end",
        "--want", "player 2 looks in first person",
        "--want", r"P2 bolt: heading .*, off by 0\.0\d \(P1's camera yaw", "--never", r"P2 bolt: .* off by (0\.[1-9]|[1-9])"],
    "p2trespasser": [   # BUG-13: P2 on Eudora's lock pad with the Trespasser: Circle starts its puzzle for him (his camera,
        # his half), his D-pad turns and picks the rings, Triangle leaves it; P1's camera stays his own
        "--level", "4", "--timeout", "800",
        "--pad", "140-146:start;340-360:circle;460-464:right;490-494:down;520-524:right;550-554:up;580-584:left;640-646:triangle",
        "--set", "split-pad-test.also=26,26", "--set", "rac1-splitscreen.debug_p2_place=near:615:0:1:0.5",
        "--set", "rac1-splitscreen.debug_p2_item=26", "--set", "rac1-splitscreen.max_distance=0",
        "--script", "wait 450; shot puzzle; wait 260; end",
        "--want", r"P2 stands on class 615 slot \d+ \(his whole state, no stand-in\)",
        "--want", r"player 2's Trespasser puzzle starts", "--want", "player 2's puzzle rings 5 4 7, turning ring 1",
        "--want", "player 2's camera is the game's camera 5 now", "--want", "player 2's puzzle rings 4 4 7, turning ring 1",
        "--want", "player 2's puzzle rings 4 4 7, turning ring 2", "--want", "player 2's puzzle rings 4 3 7, turning ring 2",
        "--want", "player 2's puzzle rings 4 3 7, turning ring 1", "--want", "player 2's puzzle rings 5 3 7, turning ring 1",
        "--want", r"player 2's Trespasser puzzle ends", "--want", "player 2's camera is the game's camera 0 now",
        "--never", "P1's camera 5", "--never", "weapon wheel shows"],
    "p1trespasser": [   # BUG-13: P1's own puzzle stays in his half (look at shot puzzle); P2's camera stays his
        "--level", "4", "--timeout", "800", "--pad", "140-146:start",
        "--set", "split-pad-test.also=26,26", "--set", "rac1-splitscreen.debug_p2_place=near:615:4",
        "--set", "rac1-splitscreen.debug_p1_place=near:615:0:1:0.5", "--set", "rac1-splitscreen.debug_p1_item=26",
        "--set", "rac1-splitscreen.max_distance=0",
        "--script", "wait 330; press circle 20; wait 130; shot puzzle; end",
        "--want", "P1's camera 5 P2's 0", "--never", "player 2's Trespasser puzzle"],
    "p2lock": [   # Trespasser, whole puzzle: P2 turns Eudora's three rings to the solution (5 right, down, 4 right,
        # down, 5 left) with his D-pad; the lock opens (states 3 and 4) as it does for P1 (look at shots solved, open)
        "--level", "4", "--timeout", "800", "--pad", "140-146:start;" + LOCK_SOLVE,
        "--set", "split-pad-test.also=26,26", "--set", "rac1-splitscreen.debug_p2_place=near:615:0:1:0.5",
        "--set", "rac1-splitscreen.debug_p2_item=26", "--set", "rac1-splitscreen.max_distance=0",
        "--set", "rac1-splitscreen.debug_watch=615",
        "--script", "wait 650; shot solved; wait 150; shot open; end",
        "--want", "player 2's puzzle rings 0 0 0, turning ring 3",
        "--want", r"debug target: slot \d+ class 615 state 0x3 .*P2 1",
        "--want", r"player 2's Trespasser puzzle ends \(slot \d+ state 4\)",
        "--want", r"debug target: slot \d+ class 615 state 0x4 ", "--never", "P1's camera 5"],
    "p1lock": [   # the control: P1 solves the same lock with the same presses; P2's puzzle never starts
        "--level", "4", "--timeout", "800", "--pad", "140-146:start", "--set", "split-pad-test.script1=" + LOCK_SOLVE,
        "--set", "split-pad-test.also=26,26", "--set", "rac1-splitscreen.debug_p1_place=near:615:0:1:0.5",
        "--set", "rac1-splitscreen.debug_p2_place=near:615:4", "--set", "rac1-splitscreen.debug_p1_item=26",
        "--set", "rac1-splitscreen.max_distance=0", "--set", "rac1-splitscreen.debug_watch=615",
        "--script", "wait 650; shot solved; wait 150; shot open; end",
        "--want", r"debug target: slot \d+ class 615 state 0x3 .*P1 1",
        "--want", r"debug target: slot \d+ class 615 state 0x4 ", "--never", "player 2's Trespasser puzzle"],
    "p2crank": [   # BUG-18: P2 grabs Novalis's bolt crank with Square, turns it to the end with his stick, the door
        # opens; his half shows the crank's camera, P1's stays his (look at shots turning, done)
        "--level", "1", "--timeout", "900", "--pad", "140-146:start;225-240:square;" + crank_turns(190),
        "--set", "rac1-splitscreen.debug_p2_place=near:280:0.6", "--set", "rac1-splitscreen.debug_p1_place=near:280:3:6",
        "--set", "rac1-splitscreen.debug_watch=280",
        "--script", "wait 300; shot turning; wait 900; shot done; end",
        "--want", r"P2 at class 280 slot \d+ \(his whole state, no stand-in\)", "--want", "player 2's bolt crank starts",
        "--want", "player 2's camera is the game's camera 5 now", "--want", "P2 state 59 ",
        "--want", "player 2's bolt crank turned 100%", "--want", r"player 2's bolt crank ends \(slot \d+ state 4\)",
        "--want", "player 2's camera is the game's camera 0 now", "--want", r"class 280 state 0x5",
        "--never", "P1 state 59 "],
    "p1crank": [   # BUG-18 control: P1 with the same input at the same crank; P2's camera stays his
        "--level", "1", "--timeout", "900", "--pad", "140-146:start",
        "--set", "split-pad-test.script1=225-240:square;" + crank_turns(190),
        "--set", "rac1-splitscreen.debug_p1_place=near:280:0.6", "--set", "rac1-splitscreen.debug_p2_place=near:280:3:6",
        "--set", "rac1-splitscreen.debug_watch=280",
        "--script", "wait 300; shot turning; wait 900; shot done; end",
        "--want", "P1 state 59 ", "--want", r"class 280 state 0x4", "--want", r"class 280 state 0x5",
        "--never", "player 2's bolt crank", "--never", "player 2's camera is the game's camera 5"],
    "p2detector": [   # P2 holds Circle with the Metal Detector over Aridia's buried bolts: he digs them (50 bolts)
        "--level", "2", "--pad", "140-146:start;360-700:circle", "--set", "split-pad-test.also=27,27",
        "--set", "rac1-splitscreen.debug_p2_item=27", "--set", "rac1-splitscreen.debug_p2_place=at:135.64,246.6,25.5,0",
        "--set", "rac1-splitscreen.max_distance=0",
        "--script", "wait 250; shot holding; wait 400; expect bolts == 50; shot after; end",
        "--want", "selected: P1 10 P2 27", "--want", r"player 2's Metal Detector is over buried bolts \(slot \d+\)",
        "--want", "P2 picked up class 14: bolts 45 -> 50"],
    "p1detector": [   # control: P1 with the same input at the same pile
        "--level", "2", "--pad", "140-146:start", "--set", "split-pad-test.script1=360-700:circle",
        "--set", "split-pad-test.also=27,27", "--set", "rac1-splitscreen.debug_p1_item=27",
        "--set", "rac1-splitscreen.debug_p1_place=at:135.64,246.6,25.5,0",
        "--set", "rac1-splitscreen.debug_p2_place=at:128.6,246.6,25.5,0", "--set", "rac1-splitscreen.max_distance=0",
        "--script", "wait 250; shot holding; wait 400; expect bolts == 50; shot after; end",
        "--never", "player 2's Metal Detector is over buried bolts"],
    "p2sea": [   # BUG-21: P2 out in Rilgar's sea presses Square: no dive, as for P1 (the sea's marker holds his
        # dive lock too); he stays on the surface (look at shot surface)
        "--level", "5", "--timeout", "600", "--pad", "140-146:start;260-264:square;400-404:square",
        "--set", "rac1-splitscreen.debug_p2_place=at:315,110,60.4,3.14", "--set", "rac1-splitscreen.max_distance=0",
        "--script", "wait 200; shot surface; wait 300; end",
        "--want", r"player 2 is in Rilgar's sea \(no diving there\)", "--want", "P2 state 55 ",
        "--never", "P2 state 51 ", "--never", "P2 state 106 "],
    "p1sea": [   # BUG-21 control: P1 in the sea's shallows presses Square: no dive
        "--level", "5", "--timeout", "600", "--pad", "140-146:start",
        "--set", "rac1-splitscreen.debug_p1_place=at:331,110,60.4,3.14",
        "--set", "rac1-splitscreen.debug_p2_place=at:338.3,108,62.7,3.14", "--set", "rac1-splitscreen.max_distance=0",
        "--script", "wait 200; press square 4; wait 100; press square 4; wait 100; end",
        "--want", "P1 state 55 ", "--never", "P1 state 51 "],
    "p2grind": [   # Grindboots: P2 jumps onto Kalebo III's long rail from its start and grinds it (state 40), past
        # its first bump (66) and on (look at shots grind, later); p1grind: P1 the same on the same ticks
        "--level", "16", "--timeout", "900", "--pad", "140-146:start;240-244:cross;240-280:ly=0",
        "--set", "split-pad-test.also=29,29", "--set", "rac1-splitscreen.debug_p2_place=at:116.5,264.06,133.6,3.14",
        "--set", "rac1-splitscreen.max_distance=0",
        "--script", "wait 130; shot jump; wait 100; shot grind; wait 300; shot later; end",
        "--want", "P2 state 7 ", "--want", "P2 state 40 ", "--want", "P2 state 66 ", "--want", "P2 state 40 ",
        "--never", "player 2 left: fell"],
    "p1grind": [
        "--level", "16", "--timeout", "900", "--pad", "140-146:start", "--set", "split-pad-test.script1=240-244:cross;240-280:ly=0",
        "--set", "split-pad-test.also=29,29", "--set", "rac1-splitscreen.debug_p1_place=at:116.5,264.06,133.6,3.14",
        "--set", "rac1-splitscreen.debug_p2_place=at:146.4,136,128.3,0", "--set", "rac1-splitscreen.max_distance=0",
        "--script", "wait 130; shot jump; wait 100; shot grind; wait 300; shot later; end",
        "--want", "P1 state 7 ", "--want", "P1 state 40 ", "--want", "P1 state 66 ", "--want", "P1 state 40 ",
        "--never", "player 1 fell out of the world"],
    "p2ledge": [   # P2 jumps at a 2 m ledge on Eudora: he grabs it (24), hangs (25), shimmies left (26) and right
        # (27) and climbs up (28) (look at shots hang, left, up); p1ledge: P1 the same on the same ticks
        "--level", "4", "--timeout", "900",
        "--pad", "140-146:start;240-244:cross;236-262:ly=0;300-340:lx=0;350-390:lx=255;420-424:cross",
        "--set", "rac1-splitscreen.debug_p2_place=at:231.6,174.9,53,-1.57", "--set", "rac1-splitscreen.max_distance=0",
        "--script", "wait 145; shot hang; wait 40; shot left; wait 50; shot right; wait 60; shot up; end",
        "--want", "P2 state 24 ", "--want", "P2 state 25 ", "--want", "P2 state 26 ", "--want", "P2 state 27 ",
        "--want", "P2 state 28 "],
    "p1ledge": [
        "--level", "4", "--timeout", "900", "--pad", "140-146:start",
        "--set", "split-pad-test.script1=240-244:cross;236-262:ly=0;300-340:lx=0;350-390:lx=255;420-424:cross",
        "--set", "rac1-splitscreen.debug_p1_place=at:231.6,174.9,53,-1.57",
        "--set", "rac1-splitscreen.debug_p2_place=at:222,166,55,0", "--set", "rac1-splitscreen.max_distance=0",
        "--script", "wait 145; shot hang; wait 40; shot left; wait 50; shot right; wait 60; shot up; end",
        "--want", "P1 state 24 ", "--want", "P1 state 25 ", "--want", "P1 state 26 ", "--want", "P1 state 27 ",
        "--want", "P1 state 28 "],
    "p2hydro": [   # Hydro-Pack (item 4): P2 dives into Pokitaru's sea (51), holds R1 (53: the pack's jets) and swims
        # on (look at shots dive, pack, later); p1hydro: P1 the same on the same ticks
        "--level", "11", "--timeout", "900", "--pad", "140-146:start;260-264:square;300-480:ly=0;330-480:r1",
        "--set", "split-pad-test.also=4,4", "--set", "rac1-splitscreen.debug_p2_place=at:365,368,224,3.14",
        "--set", "rac1-splitscreen.max_distance=0",
        "--script", "wait 150; shot dive; wait 100; shot pack; wait 150; shot later; end",
        "--want", "P2 state 55 ", "--want", "P2 state 51 ", "--want", "P2 state 53 ", "--want", "P2 state 51 "],
    "p1hydro": [
        "--level", "11", "--timeout", "900", "--pad", "140-146:start",
        "--set", "split-pad-test.script1=260-264:square;300-480:ly=0;330-480:r1", "--set", "split-pad-test.also=4,4",
        "--set", "rac1-splitscreen.debug_p1_place=at:365,368,224,3.14",
        "--set", "rac1-splitscreen.debug_p2_place=at:498.8,409,230,0", "--set", "rac1-splitscreen.max_distance=0",
        "--script", "wait 150; shot dive; wait 100; shot pack; wait 150; shot later; end",
        "--want", "P1 state 55 ", "--want", "P1 state 51 ", "--want", "P1 state 53 ", "--want", "P1 state 51 "],
    "p2air": [   # BUG-22: P2 dives on Pokitaru without the O2 Mask and stays down: the game's air meter shows his
        # air, in his half (look at shots half, low), and he drowns when it runs out, on the tick P1 does (p1air)
        "--level", "11", "--timeout", "1500", "--pad", "140-146:start;260-264:square;300-310:ly=0",
        "--set", "rac1-splitscreen.debug_p2_place=at:365,368,224,3.14", "--set", "rac1-splitscreen.max_distance=0",
        "--script", "wait 500; shot half; wait 300; shot low; wait 250; shot after; end",
        "--want", r"air meter: in player 2's half", "--want", "P2 state 51 ",
        "--want", r"air meter shows ([1-8]\d{3}), player 2's air \1\b", "--want", r"air meter shows ([1-9]\d{2,3}), player 2's air \1\b",
        "--want", "player 2 is down", "--want", "P2 state 106 at [0-9.,]+ tick 2022",
        "--never", "air meter: in player 1's half"],
    "p1air": [   # BUG-22 control: P1 the same: his meter in his half
        "--level", "11", "--timeout", "1500", "--pad", "140-146:start", "--set", "split-pad-test.script1=260-264:square;300-310:ly=0",
        "--set", "rac1-splitscreen.debug_p1_place=at:365,368,224,3.14",
        "--set", "rac1-splitscreen.debug_p2_place=at:498.8,409,230,0", "--set", "rac1-splitscreen.max_distance=0",
        "--script", "wait 500; shot half; wait 300; shot low; wait 250; shot after; end",
        "--want", "air meter: in player 1's half", "--want", "P1 state 51 ", "--want", "player 1 is down",
        "--want", "P1 state 106 tick 2022", "--never", "air meter: in player 2's half"],
    "p2persuader": [   # BUG-23: P2 with the Persuader (item 35) buys the Pyrocitor at Novalis's vendor for half its
        # price (1,250 of 2,500: shot bought shows both) and holds it after, P1 his own wrench (shot after)
        "--level", "1", "--timeout", "900", "--pad", "140-146:start;240-246:triangle;330-334:cross;360-364:cross;440-446:triangle",
        "--set", "split-pad-test.in_menus=true", "--set", "split-pad-test.also=35,35", "--set", "rac1-splitscreen.debug_p2_place=near:11",
        "--script", "bolts 20000; anyphase; wait 330; shot bought; wait 120; playonly; wait 60; shot after; expect bolts == 18750; end",
        "--want", "pad fixture: also gave 35,35", "--want", "player 2 opened the vendor's menu",
        "--want", "player 2's vendor menu closed: he asks for item 16, player 1 holds item 10",
        "--want", "selected: P1 10 P2 16", "--never", "selected: P1 16"],
    "p1persuader": [   # control: P1 the same at the same price
        "--level", "1", "--timeout", "900", "--pad", "140-146:start",
        "--set", "split-pad-test.script1=240-246:triangle;330-334:cross;360-364:cross;440-446:triangle",
        "--set", "split-pad-test.in_menus=true", "--set", "split-pad-test.also=35,35",
        "--set", "rac1-splitscreen.debug_p1_place=near:11", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--script", "bolts 20000; anyphase; wait 330; shot bought; wait 120; playonly; wait 60; shot after; expect bolts == 18750; end",
        "--want", "selected: P1 16 P2 10", "--never", "player 2 opened the vendor's menu"],
    "p2pit": [   # BUG-17: P2 drops into a pit on Kerwan on his last health point: he waits his countdown
        # beside P1 (hidden), his half above ground (look at shots down, later), and comes back there
        "--level", "3", "--timeout", "600", "--pad", "140-146:start",
        "--set", "rac1-splitscreen.debug_p2_place=at:271.98,109.89,56,1.57", "--set", "rac1-splitscreen.debug_p2_health=1",
        "--script", "wait 215; shot down; wait 200; shot later; wait 150; shot back; end",
        "--want", "player 2 fell out of the world on his last health point", "--want", r"player 2 joined at .* health 0",
        "--want", "player 2 is down: back beside player 1", "--want", "notice: Player 2 is down",
        "--want", r"player 2 down: his camera [0-9]\.\d above player 1's feet",
        "--want", "player 2 left: back beside player 1", "--want", r"player 2 joined at .* health 1",
        "--never", r"player 2 down: his camera -", "--never", r"player 2 down: his camera \d\d"],
    "idle1m": [   # BUG-15: his join puts him ~1.8 m off; a 1 m limit recalled him every second while both stood
        "--pad", "140-146:start", "--set", "rac1-splitscreen.max_distance=1",
        "--script", "wait 345; shot idle; end",
        "--want", "player 2 joined at", "--never", "player 2 left: distance limit"],
    "walk1m": [   # BUG-15: the limit still holds once they part
        "--pad", "140-146:start", "--set", "rac1-splitscreen.max_distance=1",
        "--script", "wait 200; stick 0 -1 120; wait 60; shot walked; end",
        "--want", "player 2 joined at", "--want", "TD step \\d+: stick", "--want", "player 2 left: distance limit",
        "--want", "player 2 joined at"],
    "limits": [   # BUG-16: the page shows the launcher's own values, and its steps go on from them
        "--pad", "140-146:start", "--set", "rac1-splitscreen.max_distance=9",
        "--set", "rac1-splitscreen.rope_length=5", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--script", "wait 300; anyphase; press start 6; wait 40; press up 6; wait 20; press cross 6; wait 40; "
                    + "press down 6; wait 12; " * 5 + "press cross 6; wait 40; "
                    + "press down 6; wait 12; " * 3 + "shot page; press right 6; wait 20; "
                    + "press down 6; wait 12; " * 2 + "press left 6; wait 20; shot changed; "
                    "press triangle 6; wait 30; press triangle 6; wait 30; press start 6; playonly; wait 60; end",
        "--want", "player 2 joined at", "--want", "pause menu page: rope 5 m, max distance 9 m",
        "--want", r"pause menu: item 3 set to choice \d+ \(rope 10 m\)",
        "--want", r"pause menu: item 5 set to choice \d+ \(max distance 0 m\)"],
    "rejoin": [   # BUG-20: "Player 2 left" goes when he joins again, and by itself 3 seconds after a leave
        "--level", "1", "--pad", "140-146:start;200-365:select;480-486:start;800-1000:select",
        "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--script", "wait 225; shot solo; wait 210; shot joined; wait 800; shot leftgone; end",
        "--want", "notice: Player 2 left", "--want", "notice cleared", "--want", r"player 2 joined at",
        "--want", "player 2 left: Select held", "--want", "notice: Player 2 left", "--want", "notice cleared"],
    # BUG-24, the HUD in both layouts. What it looks like is for the eye (the shots); where each part goes, the
    # health cells and the opacities are checked in tests/logic_test.cpp.
    "hudwrench": [   # P2's ammo panel closes with the Wrench out and opens with his weapon, as P1's does (shot p1wrench)
        "--pad", "140-146:start;330-336:square;520-526:circle", "--set", "split-pad-test.give=15",
        "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--script", "wait 120; shot gun; wait 200; shot wrench; wait 160; shot gunagain; press square 6; wait 100; shot p1wrench; end",
        "--want", "player 2's ammo panel shows item 15", "--want", "player 2's ammo panel closes",
        "--want", "player 2's ammo panel shows item 15"],
    "hudcells5": [   # five cells, three over two, P1 hurt down to 1, P2 full
        "--pad", "140-146:start", "--set", "split-pad-test.give=15", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--set", "rac1-splitscreen.debug_p1_health=5",
        "--script", "wait 200; hurt 1; wait 30; shot one; wait 45; hurt 1; wait 75; hurt 1; wait 75; hurt 1; wait 30; shot four; "
                    "expect health == 1; end",
        "--want", r"player 2's health raised from 4 to 5 \(the maximum is 5 now\)"],
    "hudcells8": [   # eight, four over four, top and bottom; P2 joined hurt
        "--pad", "140-146:start", "--set", "split-pad-test.give=15", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--set", "rac1-splitscreen.layout=top_bottom", "--set", "rac1-splitscreen.debug_p2_health=2",
        "--set", "rac1-splitscreen.debug_p1_health=8",
        "--script", "wait 200; hurt 1; wait 30; shot one; wait 45; hurt 1; wait 75; hurt 1; wait 30; shot three; expect health == 5; end",
        "--want", r"player 2's health raised from 2 to 6 \(the maximum is 8 now\)"],
    "hudwheel": [   # top and bottom: P2's wheel, then P1's, each whole inside its half, below the strip
        "--pad", "140-146:start;200-270:triangle;225-262:triangle+ly=0", "--set", "split-pad-test.give=15",
        "--set", "split-pad-test.also=10,11", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--set", "rac1-splitscreen.layout=top_bottom",
        "--script", "wait 115; shot p2wheel; wait 100; press triangle 45; shot p1wheel; wait 60; end",
        "--want", "the weapon wheel shows in player 2's half", "--want", "the weapon wheel shows in player 1's half"],
    "hudpuzzle": [   # top and bottom: the Trespasser's puzzle whole in P2's half, nothing of it in P1's
        "--level", "4", "--timeout", "800", "--pad", "140-146:start;340-360:circle",
        "--set", "split-pad-test.give=15", "--set", "split-pad-test.also=26,26",
        "--set", "rac1-splitscreen.debug_p2_place=near:615:0:1:0.5", "--set", "rac1-splitscreen.debug_p2_item=26",
        "--set", "rac1-splitscreen.max_distance=0", "--set", "rac1-splitscreen.layout=top_bottom",
        "--script", "wait 420; shot puzzle; end", "--want", "player 2's Trespasser puzzle starts"],
    "hudair": [   # top and bottom: P2 under water: the air meter whole in his half, the water's tint in his alone
        "--level", "11", "--timeout", "1500", "--pad", "140-146:start;260-264:square;300-310:ly=0",
        "--set", "rac1-splitscreen.debug_p2_place=at:365,368,224,3.14", "--set", "rac1-splitscreen.max_distance=0",
        "--set", "rac1-splitscreen.layout=top_bottom", "--script", "wait 500; shot half; end",
        "--want", "air meter: in player 2's half", "--want", "player 2's camera is under water"],
    "hudmessage": [   # what P2 picked up is said in both halves, not across the divider
        "--pad", "140-146:start;210-216:square;240-246:square;270-276:square;330-336:square;380-420:ly=0",
        "--set", "rac1-splitscreen.debug_p2_place=near:511", "--set", "rac1-splitscreen.max_distance=100",
        "--set", "split-pad-test.give=15", "--script", "wait 280; shot message; wait 150; end",
        "--want", "messages across the picture: 1", "--want", "messages across the picture: 0"],
    "p2ammowrench": [   # BUG-12: P1 holds the Wrench (no panel of his): P2's half still shows his Blaster's
        "--pad", "140-146:start", "--set", "split-pad-test.give=15",
        "--set", "rac1-splitscreen.debug_p2_place=ahead:3", "--set", "rac1-splitscreen.debug_p1_item=8",
        "--script", "wait 330; shot panels; end",
        "--want", r"player 2's ammo panel in HUD slot \d+", "--want", r"player 2's ammo panel shows item 15: \d+ of \d+, P1 holds item 8",
        "--never", "refused its offset"],
    "p2vendor": [   # US-36: P2 beside the vendor presses Triangle: its menu opens; he closes it with his Triangle, the split comes back
        "--pad", "140-146:start;240-246:triangle;420-426:triangle", "--set", "split-pad-test.in_menus=true",
        "--set", "rac1-splitscreen.debug_p2_place=near:11",
        "--script", "anyphase; wait 300; expect phase == 5; shot vendor; wait 120; playonly; wait 60; shot after; end",
        "--want", "debug place: P2 beside class 11", "--want", r"player 2 uses class 11 \(slot \d+\) with Triangle",
        "--want", "player 2's vendor menu lists what is for sale", "--want", "player 2 opened the vendor's menu",
        "--want", "the vendor's menu is open: both controllers steer it",
        "--want", "views: split screen on"],
    "nolimit": [   # US-37: Max distance Off: P2 60 m ahead stays there
        "--pad", "140-146:start", "--set", "rac1-splitscreen.debug_p2_place=ahead:60",
        "--set", "rac1-splitscreen.max_distance=0",
        "--script", "wait 400; shot apart; end",
        "--want", "player 2 joined at", "--never", "distance limit", "--never", "the rope pulls"],
    "limit": [   # US-37's control: the same with the limit at 50 m brings P2 back
        "--pad", "140-146:start", "--set", "rac1-splitscreen.debug_p2_place=ahead:60",
        "--script", "wait 400; end",
        "--want", "player 2 joined at", "--want", "distance limit"],
    "magnet": [   # BUG-6: on Oltanis's magnetic strip with the Magneboots worn: both walk on it, P2 with his own boots
        "--level", "14", "--pad", "140-146:start", "--set", "split-pad-test.also=28",
        "--set", "rac1-splitscreen.debug_magnet=4",
        "--set", "rac1-splitscreen.debug_p2_place=at:141.7,56.2,69.0,-0.785",
        "--set", "rac1-splitscreen.debug_p1_place=at:138.7,59.2,69.0,-0.785",
        "--script", "wait 200; shot magnet; end",
        "--want", "player 1 wears the Magneboots", "--want", "player 2 joined at",
        "--want", r"P1 magnet 1 gravity 1 .* boots (\d+) class 173 on magnetic 1 lock 0 boots (?!\1 )\d+ class 173 on magnetic 1 lock 0; P2 magnet 1 gravity 1",
        "--never", "player 2 left: fell out of the world", "--never", "player 1 fell out of the world"],
    "p2door": [   # BUG-7: P2 alone at a Novalis sliding door (P1 far away, no limit): it opens for him
        "--pad", "140-146:start", "--set", "rac1-splitscreen.debug_p2_place=near:768:0",
        "--set", "rac1-splitscreen.max_distance=0",
        "--script", "wait 300; shot door; end",
        "--want", "debug place: P2 beside class 768", "--want", "P2 stands in for the hero at class 768",
        "--want", r"debug target: slot \d+ class 768 state 0x[23]", "--never", "player 2 left"],
    "p2lift": [   # BUG-7: P2 alone on Oltanis's elevator (class 685; P1 far away, no limit): it starts and
        # carries him up. A new game has it upside down (its start wants the rider's up along its own,
        # for P1 too), so the test turns it upright first; P1 stays where he is.
        "--level", "14", "--timeout", "800", "--pad", "140-146:start",
        "--set", "rac1-splitscreen.debug_p2_place=near:685:0:1:0.6", "--set", "rac1-splitscreen.max_distance=0",
        "--set", "rac1-splitscreen.debug_watch=685", "--set", "rac1-splitscreen.debug_lift_flip=1",
        "--script", "wait 650; shot lift; end",
        "--want", "debug place: P2 beside class 685", "--want", "P2 stands on class 685",
        "--want", r"watch 685: \[slot \d+ state 2 at [\d.]+,[\d.]+,6\d\.\d+ rot [^\]]*\] P1 255\.\d+,155\.\d+,47\.\d+ .*P2 [\d.]+,[\d.]+,6\d\.",
        "--never", "player 2 left"],
    "p2elevator": [   # BUG-7: P2 alone on Novalis's elevator (class 726; P1 beside it, no limit): it carries him down
        "--pad", "140-146:start", "--set", "rac1-splitscreen.debug_p2_place=near:726:0:1:0.6",
        "--set", "rac1-splitscreen.max_distance=0", "--set", "rac1-splitscreen.debug_watch=726",
        "--script", "wait 450; end",
        "--want", "P2 stands on class 726",
        "--want", r"watch 726: \[slot \d+ state \d+ at [\d.]+,[\d.]+,4\d\.\d+ .*P2 [\d.]+,[\d.]+,4\d\.\d+ ground 726",
        "--never", "player 2 left"],
    "p2switch": [   # BUG-7: P2 alone on Oltanis's step-on switch (class 1416, P1 far away): it is pressed
        "--level", "14", "--timeout", "600", "--pad", "140-146:start",
        "--set", "rac1-splitscreen.debug_p2_place=at:211.90,201.95,51.5", "--set", "rac1-splitscreen.max_distance=0",
        "--set", "rac1-splitscreen.debug_watch=1416",
        "--script", "wait 300; end",
        "--want", r"watch 1416: .*\[slot \d+ state 2 at 211\.90,201\.95.* P1 255\.\d+,155\.\d+,47\.\d+ ground -1 .* P2 211\.\d+,201\.\d+,5\d\.\d+ ground 1416",
        "--never", "player 2 left"],
    "p2platform": [   # BUG-7: P2 alone on Oltanis's moving platform (class 903, P1 far away): it carries him down
        "--level", "14", "--timeout", "800", "--pad", "140-146:start",
        "--set", "rac1-splitscreen.debug_p2_place=near:903:0:1:0.6", "--set", "rac1-splitscreen.max_distance=0",
        "--set", "rac1-splitscreen.debug_watch=903",
        "--script", "wait 650; end",
        "--want", r"watch 903: \[slot \d+ state 1 at 23[5-9]\.\d+,19\d\.\d+,(39|4\d)\.\d+ .*P1 255\.\d+,155\.\d+,47\.\d+ .*P2 23[5-9]\.\d+,19\d\.\d+,(39|4\d)\.",
        "--never", "player 2 left"],
    "p1wheel": [   # US-33: P1's weapon wheel opens in his half, the split stays; then P1 pauses and resumes
        "--pad", "140-146:start", "--set", "split-pad-test.give=15", "--set", "split-pad-test.also=10,11",
        "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--script", "wait 60; press triangle 40; shot wheel; wait 30; anyphase; press start 6; wait 40; press start 6; "
                    "playonly; wait 3; shot resumed; end",
        "--want", "the weapon wheel shows in player 1's half", "--never", "the weapon wheel shows in player 2's half"],
    "p2menu": [   # US-27: P2's Start opens the pause menu, controller 2 equips the Thruster-Pack
        "--pad", "140-146:start;200-206:start;240-246:down;270-276:cross;320-326:right;350-356:cross;"
                 "390-396:triangle;430-436:start;480-486:cross;488-540:cross",
        "--set", "split-pad-test.give=15", "--set", "split-pad-test.also=3,10", "--set", "split-pad-test.in_menus=true",
        "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--script", "wait 60; anyphase; wait 110; shot menu; wait 80; shot gadgets; wait 80; playonly; wait 50; shot after; "
                    "wait 20; shot hover; expect phase == 3; end",
        "--want", "pause menu opened by player 2", "--want", "player 2's pause menu closed: his item 15, pack 3",
        "--want", "packs: P1 0 P2 3"],
    "keep": [   # US-30: P2 picks the Bomb Glove and the Thruster-Pack, the ship flies to Aridia, he keeps both
        "--timeout", "500", "--set", "rac1-splitscreen.debug_travel=2:230",
        "--pad", "140-146:start;200-250:triangle;215-250:triangle+ly=0;250-262:ly=0;"
                 "300-306:start;340-346:down;370-376:cross;420-426:right;450-456:cross;490-496:triangle;530-536:start",
        "--set", "split-pad-test.give=15", "--set", "split-pad-test.also=3,10", "--set", "split-pad-test.in_menus=true",
        "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--script", "wait 60; anyphase; wait 380; playonly; wait 1220; "
                    "playonly; wait 240; expect level == 2; shot arrived; end",
        "--want", "selected: P1 15 P2 10", "--want", "player 2's pause menu closed: his item 10, pack 3",
        "--want", "player 2 left: the level was made again", "--want", "join: player 2 asks for his item 10 and pack 3",
        "--want", "player 2 joined at .* health 4", "--want", "selected: P1 15 P2 10, packs: P1 0 P2 3"],
    "nanotech": [   # US-29: P2 joins hurt beside a nanotech crate, breaks it and is healed
        "--pad", "140-146:start;210-216:square;240-246:square;270-276:square;330-336:square",
        "--set", "rac1-splitscreen.debug_p2_place=near:501", "--set", "rac1-splitscreen.max_distance=100",
        "--set", "rac1-splitscreen.debug_p2_health=2",
        "--script", "wait 280; shot swing; wait 220; shot after; end",
        "--want", "player 2 joined at .* health 2", "--want", r"debug target: slot \d+ destroyed", "--want", "P2 healed to 3"],
    "ammocrate": [   # US-29: P2 breaks a bolt crate and an ammo crate: he takes the bolts, the ammo is shared
        "--pad", "140-146:start;210-216:square;240-246:square;270-276:square;330-336:square;380-420:ly=0",
        "--set", "rac1-splitscreen.debug_p2_place=near:511", "--set", "rac1-splitscreen.max_distance=100",
        "--set", "split-pad-test.give=15",
        "--script", "wait 280; shot swing; wait 260; shot after; expect bolts > 0; end",
        "--want", "P2 picked up class 1[3-6]: bolts", "--want", r"debug target: slot \d+ destroyed",
        "--want", r"P2 picked up class \d+: item \d+ ammo \d+ -> \d+"],
    "gold": [   # US-29: P2, 76 m from P1, takes a gold bolt
        "--pad", "140-146:start;200-230:ly=0",
        "--set", "rac1-splitscreen.debug_p2_place=near:1134:0.4", "--set", "rac1-splitscreen.max_distance=100",
        "--script", "wait 200; shot gold; end",
        "--want", "debug place: P2 beside class 1134", "--want", "debug target: slot \\d+ class 1134 state 0x2",
        "--never", "distance limit"],
    "upgrade": [   # US-29: a nanotech upgrade raises P1 to 5: P2 gains the same point and his half shows 5 cells
        "--pad", "140-146:start", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--set", "rac1-splitscreen.debug_p2_health=3", "--set", "rac1-splitscreen.debug_p1_health=5",
        "--script", "wait 200; shot upgraded; end",
        "--want", "player 2 joined at .* health 3", "--want", "debug: player 1's health set to 5",
        "--want", r"player 2's health raised from 3 to 4 \(the maximum is 5 now\)"],
    "swing": [   # US-28: P2 fires the Swingshot at a versatarget in Kerwan and swings across
        "--level", "3",
        "--pad", "140-146:start;230-234:cross;234-270:circle",
        "--set", "rac1-splitscreen.debug_p2_place=near:758:3:12", "--set", "rac1-splitscreen.debug_p1_place=near:758:5:12",
        "--set", "split-pad-test.give=12",
        "--script", "wait 75; shot swinging; wait 60; end",
        "--want", "P2 state 44 at", "--want", "P2 state 45 at"],
    "swingjoin": [   # P2 leaves and returns beside a swinging target while P1 jumps with the Swingshot:
        # the return waits until P1 lands, and P2 keeps his own arm-pose manipulator (both crashed)
        "--level", "3",
        "--pad", "140-146:start;300-420:select;440-446:start",
        "--set", "rac1-splitscreen.debug_p2_place=near:803:3:14", "--set", "rac1-splitscreen.debug_p1_place=near:803:3:14",
        "--set", "split-pad-test.give=12",
        "--script", "wait 60; press cross 4; press circle 30; wait 170; press cross 4; press circle 30; wait 60; end",
        "--want", "player 2 left: Select held", "--want", "player 1 is off the ground; player 2 joins when he lands"],
    "visibomb": [
        "--pad", "140-146:start;" + ";".join(f"{t}-{t + 10}:circle" for t in range(160, 400, 20)),
        "--set", "split-pad-test.give=13", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",   # (tests log each ammo spend)
        "--script", "wait 100; press circle 10; wait 200; shot after; expect health == 4; end",
        "--want", "pad fixture: gave item 13", "--want", "player 2 can't fire the Visibomb",
        "--never", r"take_ammo .*\(P2\)"],
    "holo": [   # BUG-10: P2 puts on the Hologuise and takes it off by switching weapon: his own moby again, never P1's
        "--timeout", "450",
        "--pad", "140-146:start;400-406:circle;600-650:triangle;615-650:triangle+ly=0;650-662:ly=0;900-950:ly=0",
        "--set", "split-pad-test.give=15", "--set", "split-pad-test.also=31", "--set", "rac1-splitscreen.debug_p2_item=31",
        "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--script", "wait 200; shot disguised; wait 500; shot after; wait 100; expect health == 4; end",
        "--want", r"P2 holo: hero moby \d+ \(class 634", "--want", r"P2 holo: hero moby (\d+) \(class 0; figure \1,",
        "--want", "P2 state 3 ", "--never", "made player 1's moby his"],
    "holop1": [   # BUG-10: P1 puts on the Hologuise: still Ratchet, P2 stays
        "--pad", "140-146:start", "--set", "split-pad-test.give=15", "--set", "split-pad-test.also=31",
        "--set", "rac1-splitscreen.debug_p1_item=31", "--set", "rac1-splitscreen.debug_p2_place=ahead:3",
        "--script", "wait 200; press circle 6; wait 130; shot p1disguised; wait 100; end",
        "--want", "P1 made class 634", "--never", "not Ratchet", "--never", "player 2 left"],
    "clank": [   # US-38: Orxon starts as Clank: P2's Start waits for Ratchet; Clank walks, jumps, punches, glides
        "--level", "10", "--timeout", "400", "--pad", "140-146:start;400-406:start",
        "--script", "wait 150; stick 0 1 90; press cross 6; wait 20; press cross 30; wait 30; press square 6; wait 40; "
                    "stick 1 0 60; shot clank; expect level == 10; expect health > 0; end",
        "--want", "player 2 waits: player 1 is Clank \\(hero class 87\\)", "--never", "player 2 joined"],
    "giant": [   # US-38: Quartu's pad: P1 turns into Giant Clank (P2 waits, full screen), punches, walks back onto
        # the pad and turns small: P2 joins again
        "--level", "15", "--timeout", "700", "--pad", "140-146:start",
        "--set", "rac1-splitscreen.debug_p2_place=ahead:3", "--set", "rac1-splitscreen.debug_p1_place=at:130.50,222.41,26.2",
        "--script", "wait 250; anyphase; wait 120; press triangle 6; wait 250; playonly; press square 6; wait 60; shot giant; "
                    "stick 0 -1 120; wait 20; press triangle 6; wait 300; playonly; wait 200; shot small; "
                    "expect health > 0; expect state == 0; end",
        "--want", "player 2 joined", "--want", r"player 2 left: player 1 is Giant Clank \(hero class 419\)",
        "--want", "player 2 joined"],
    "jet": [   # US-38: Gemlik Base's trigger starts the ship's flying section: P2 waits, P1 flies full screen
        "--level", "13", "--timeout", "700", "--pad", "140-146:start;700-706:start",
        "--set", "rac1-splitscreen.debug_p2_place=ahead:3", "--set", "rac1-splitscreen.debug_p1_place=at:461.63,533.36,316.5",
        "--script", "wait 250; anyphase; wait 400; shot jet1; stick 0 1 120; press cross 30; wait 300; shot jet2; "
                    "expect state == 50; expect level == 13; end",
        "--want", "player 2 joined", "--want", "player 2 left: player 1 is in the ship",
        "--want", "player 2 waits: player 1 is in the ship", "--never", "fell out of the world"],
    "hover": [   # US-38: Rilgar's hoverboard race (P1 steps onto the board, Hoverboard owned): P2 waits, the race is full screen
        "--level", "5", "--timeout", "600", "--pad", "140-146:start", "--set", "split-pad-test.also=30",
        "--set", "rac1-splitscreen.debug_p2_place=ahead:3", "--set", "rac1-splitscreen.debug_p1_place=near:439:1.5",
        "--script", "wait 250; anyphase; wait 60; press cross 6; wait 150; shot race1; wait 200; shot race2; "
                    "expect state > 100; expect level == 5; end",
        "--want", "player 2 joined", "--want", "player 2 left: player 1 is on the hoverboard"],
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
MORE = [9, 14, 21, 24, 25]   # US-40: Suck Cannon, Taunter, Morph-o-Ray, Drone Device, Decoy Glove


def weapon(item):
    """P2 beside a peckbot (5 m; 2 m for the Pyrocitor, 4 m for the Tesla Claw, which reach less far), firing for 8 s.
    (The Tesla Claw from 2 m has P2 drop off a ledge beside a peckbot it then can't reach: P1 neither.)"""
    away = 2 if item == 16 else 4 if item == 19 else 5
    return [
        "--pad", "140-146:start;" + ";".join(f"{t}-{t + 10}:circle" for t in range(160, 640, 20)),
        "--set", f"split-pad-test.give={item}",
        "--set", f"rac1-splitscreen.debug_p2_place=near:577:{away}", "--set", "rac1-splitscreen.max_distance=100",
        "--script", "wait 100; shot firing; wait 420; shot after; end",
        "--want", f"pad fixture: gave item {item}", *(KILLS.get(item) or ["--want", r"debug target: slot \d+ destroyed"])]


# US-40: what the items that don't kill a peckbot in 8 s show (P1's the same, measured): the Drone
# Device and the Decoy Glove his item use (state 35), the Taunter nothing of his but no crash.
KILLS = {14: ["--never", "P2 state 35 "], 24: ["--want", "P2 state 35 "], 25: ["--want", "P2 state 35 "]}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--sdk", required=True)
    ap.add_argument("names", nargs="*", default=[n for n in SCENARIOS if n != "recalls"])
    args = ap.parse_args()
    names = []
    for name in args.names:
        names += [f"w{i}" for i in FIRING] if name == "weapons" else [f"w{i}" for i in MORE] if name == "more" else [name]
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
