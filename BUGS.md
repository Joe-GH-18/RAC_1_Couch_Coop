# Split-screen bugs

Tested on 15 December 2026 (fixes re-tested 16 December 2026: full regression, 96 runs, all passed) in OpenRAC PAL, Linux, OpenGL, with the local working tree based on `a0fd974`. These runs used scripted controller input and scratch saves. IDs continue the list in [USER_STORIES.md](USER_STORIES.md). The launcher settings below were supplied through the test driver's per-run overrides.

[Gameplay checks and remaining gaps](docs/bugs/gameplay.md)

## BUG-18 — P2 cannot turn the Novalis bolt crank

**Medium severity.** P1 has to operate the crank for the team.

1. Go to the crank in front of the double door on Novalis at (172.84, 90.58, 62.00). Stand P2 facing the crank with P1 a few steps behind.
2. Press Square and rotate the left stick. Repeat with P1 at the same spot in a fresh session.

**Observed.** P2 performs a regular wrench swing (state 19) and then walks around. The crank stays in state 1 at rotation −1.00 and the door stays shut. P1 grabs the crank (state 59), changes the crank to state 3, rotates it and opens the door. P2 failed with P1 both nearby and at the level start.

**Expected.** P2 should engage the crank and turn it with the same input as P1.

[P2 with P1 nearby](docs/bugs/crank-near.png) · [P2 result](docs/bugs/crank-p2.png) · [P1 control](docs/bugs/crank-p1.png)

```sh
python3 tests/scenario.py --sdk "$SDK" --name crank --level 1 \
  --pad '140-146:start;225-240:square;275-300:lx=255;300-325:ly=255;325-350:lx=0;350-375:ly=0;375-400:lx=255' \
  --set rac1-splitscreen.debug_p2_place=near:280:0.6 \
  --set rac1-splitscreen.debug_p1_place=near:280:3:6 \
  --set rac1-splitscreen.debug_watch=280 \
  --script 'wait 100; shot hit; wait 60; shot twist; wait 120; shot end; end'
```

**Root cause.** The crank's own update (`bolt_crank_update`, Novalis L01 0x2E1FE0) is what grabs a hero: it checks the hero's distance (1.75 across), facing and height, that the Wrench is held, and Square on the game's one controller, then puts the hero in the crank state (0x3B) and starts a camera script (`jet_mount`, camera 5). For P2 the mod ran the crank's update with only a port stand-in (P2's position on P1's hero block), so the crank read P1's held item and P1's controller, and the port leaves out a camera script asked under a stand-in. P2's Square reached only his own update, which swung the Wrench.

**Fix.** A bolt crank within its reach of P2, or one he is turning, updates with P2's whole state (hero block, pad, aux block and his camera) instead of a stand-in, the same lend the Trespasser's lock gets since BUG-13 (`world_update` in `src/mod.cpp`). While he turns it (crank state 3) it stays his, since its update lets go of a hero who is not in the crank state.

**Verified.** In the game P2 grabs the crank (state 59), his half shows the crank's own camera while P1's stays his, his stick turns it to 100%, the crank goes to its done states 4 and 5 and the double door opens. P1 with the same input at the same crank: the same states on the same ticks (59 at 675/676, idle at 1004, walking at 1846), the crank's camera in P1's half only.

**Tests.** `p2crank` and its control `p1crank` in `tests/run_scenarios.py`.

**Status.** Fixed.

## BUG-19 — Rilgar’s water surface disappears in P2’s view

**Medium severity.** The missing surface makes it hard to see where the shore ends.

1. Leave P1 at the Rilgar starting point. Put P2 in the shallows at (331, 110, 60.4) facing out to sea.
2. Float, jump out with Cross and land. Repeat with P1 in that spot and P2 on shore.

**Observed.** P2 swims over exposed seabed. The far water has a sharp cutoff and the fish appears suspended in the air. Ripples and splashes still play. With P1 in the same position, the ocean covers the seabed. Both players entered swim state 55, jumped in state 18 and returned to 55.

I also reproduced this by [walking in from the normal spawn](docs/bugs/sea-walk.png) without debug placement. With P1 positioned on shore facing the same stretch of sea, [the missing water returned](docs/bugs/sea-facing.png) in P2’s view.

**Expected.** Both cameras should show the water where the character is swimming.

[P2 view on the right](docs/bugs/sea-p2.png) · [P1 control on the left](docs/bugs/sea-p1.png)

```sh
python3 tests/scenario.py --sdk "$SDK" --name sea --level 5 \
  --pad '140-146:start;280-350:cross' \
  --set rac1-splitscreen.debug_p2_place=at:331,110,60.4,3.14 \
  --script 'wait 90; shot float; wait 45; shot jump; wait 110; shot land; end'
```

**Root cause.** Rilgar's sea is the level's liquid grid (class 879), drawn from a game draw callback that culls the grid's 7 x 7-cell blocks against the game's camera (the camera block's world-to-clip matrix at 0x187040 + 0x100; `func_L02_00250720`). The port draws every mod view from the same scene as the window (SDK `docs/views.md`), so P2's half only ever has the sea blocks that P1's camera keeps. Confirmed in the game: with P2 floating still and P1 turning his camera toward the sea, the water fills into P2's half block by block (run `seaturn`).

**Fix.** Not fixed in the mod. The cull runs inside the game's draw, between the frame's setup and the picture, where the SDK gives a mod no call. The two routes the SDK has change P1's picture as well (`camera_fov` opens the game's view tests only by widening the lens), and calling the sea's draw a second time would blend the water twice where both views see it. The port opens this same cull for wide pictures (`rac1/host/wide_view.c`, the `fix_wide_liquids` game fix); opening it for a mod's views too (the union of the window's camera and the views', or no block cull while a mod draws views) would fix it.

**Port details (OpenRAC PAL build, read from the binary's symbols, 16 December 2026).** The port already wraps the cull: `func_L02_00250720` calls the game's `func_L02_00250720__game` with the clip matrix at 0x187140 divided by a widening factor (`wide_open_matrix`) and puts it back after. The factor is `g_view_opened × picture_wider()` and applies only with the `fix_wide_liquids` game fix on. Both values belong to the port: `render_scene` sets `g_view_opened` from its own field of view each frame. The effect lists (`run_numbered`) get the same treatment.

**Why the mod can't do it.** The matrix is built in the game's draw (`func_001EB7C0` → `func_001F2608`), and the sea's callback runs later in that same draw. Neither is a hook point, and no mod call runs between them. Widening the factor could not fix it anyway: even an unlimited factor keeps only what lies in front of P1's camera, so the sea behind P1 would still be missing whenever P2 looks back past him.

**What the port would need.** While a mod draws views, run the liquid cull against each view's camera as well as the window's, or skip the block cull, for example with the wrapper calling `__game` with an all-pass matrix. The grid is drawn once either way, so no water is blended twice.

**Status.** Open: needs port support. Reproduction steps unchanged.

## BUG-20 — “Player 2 left” remains visible after P2 rejoins

**Low severity.** The on-screen messages contradict each other. Gameplay resumes correctly.

1. Join P2, then hold Select until solo play returns.
2. Press Start on controller 2 while the leave notification is still visible.

**Observed.** The screen splits and shows “Player 2 joined” at the bottom while the top still says “Player 2 left”. This happened in both layouts and again with a longer solo interval.

**Expected.** Clear or replace the old notification when P2 rejoins.

[Both messages on the same frame](docs/bugs/rejoin.png)

```sh
python3 tests/scenario.py --sdk "$SDK" --name rejoin --level 1 \
  --pad '140-146:start;200-365:select;480-486:start' \
  --set rac1-splitscreen.debug_p2_place=ahead:3 \
  --script 'wait 225; shot solo; wait 145; shot back; wait 65; shot joined; end'
```

**Root cause.** `play_notice` lines stay until the mod that set them clears them: the port shows them as a card with no time of its own (`debug/picture.cpp`, `seconds = 0`). The mod set its notices (Player 2 left, is down, waits for Ratchet, joins when Ratchet is back, Player 1 is down) and never cleared any, so "Player 2 left" stayed for the rest of the session, also after a rejoin.

**Fix.** The mod keeps its notice's time (`notice`, `notice_clear`, `notice_tick` in `src/mod.cpp`): "Player 2 left" for 3 seconds, a player down for his countdown, the waits until P2 joins. A join clears any notice.

**Verified.** In the game the notice shows while P2 is gone, is gone on the frame he rejoins, and after a later leave it goes by itself 3 seconds on. The leave and join themselves are unchanged.

**Test.** `rejoin` in `tests/run_scenarios.py`.

**Status.** Fixed.

## BUG-17 — P2 sees the underside of the map during the respawn countdown

**Low severity, fixture reproduction only.** A normal jump into a pit still needs verification. The test starts P2 below the terrain to force a last-health fall.

1. Run the command below on Novalis. It gives P2 one health point and places P2 12 m below P1.
2. Watch the right half as the countdown runs.

**Observed.** At both “Back in 4” and “Back in 1”, P2 sees the underside of the terrain against empty sky. P1’s view stays normal. The countdown completes.

**Expected.** Keep an above-ground view or cover the out-of-bounds camera while P2 waits.

[Four seconds remaining](docs/bugs/down.png) · [One second remaining](docs/bugs/countdown.png)

```sh
python3 tests/scenario.py --sdk "$SDK" --name qa_skip \
  --pad '140-146:start;305-440:select;460-466:start' \
  --set rac1-splitscreen.debug_p2_place=below:12 \
  --set rac1-splitscreen.debug_p2_health=1 \
  --script 'wait 180; shot down; wait 150; shot rejoin; wait 100; end'
```

**Root cause.** When P2 fell out of the world on his last health point, the mod only set his health to 0: his countdown then ran with his hero still falling under the level, and his camera (the game's own, run for him) followed him down. P1 in the same case is moved, hidden, beside P2 at once (`p1_out`), so his camera stays in the level.

**Fix.** P2 gets the same: he is brought in, hidden, beside P1 with no health (`join(mod, true)`: the fresh copy a fall he lives through already gets, with P1's camera), and waits his countdown there.

**Verified.** In the game with the reported fixture (12 m below P1 on Novalis) and with a real pit: P2 dropped into the drop beside Kerwan's start on his last health point. In both, his half shows the level beside P1 through "Back in 5" to "Back in 1", and he comes back beside P1. His camera stays 1.7 above P1's feet during the countdown (logged each second). P1's own pit fall (`p1pit`) and P2's death by enemies (`p2death`) pass unchanged.

**Test.** `p2pit` in `tests/run_scenarios.py` (Kerwan's pit, his camera's height checked each second).

**Status.** Fixed.

## BUG-21 to BUG-23 — fixed in an earlier session, recorded here

These fixes and their tests were in the working tree with no entry in this file. All passed in the full regression on 16 December 2026.

- **BUG-21, diving in Rilgar's sea.** P2 could dive where the game lets nobody dive. The sea's marker (its own update) now runs with P2's hero too, so it holds his dive lock as it holds P1's. Tests: `p2sea`, and the control `p1sea`.
- **BUG-22, the air meter.** The game has one air meter, and it read P1's air. While P2 swims without the O2 Mask and P1 doesn't, the meter shows P2's air in P2's half, and P2 drowns on the same tick P1 would. The underwater fill is also cut into the right half. Tests: `p2air`, and the control `p1air`.
- **BUG-23, the Persuader at the vendor.** P2 buys at half price, and what he buys goes into his hands, not P1's. Tests: `p2persuader`, and the control `p1persuader`.

## BUG-24 — The HUD: cut, spilling over the divider, or not the game's

**Medium severity.** Found on 17 December 2026 by comparing screenshots of both layouts with the game without the mod (US-6's comparison by eye, never made before).

**Observed, cause and fix.**

| Observed | Root cause | Fix |
| --- | --- | --- |
| After a nanotech upgrade the second row of health cells was cut off and drawn across the divider; P2's cells turned into stray digits | The HUD strip was 70 rows high and laid out for one row of four cells. Five cells stand three over two, eight four over four, down to row 92 | The strip is 96 rows; each cell is taken from and put in its own place (`logic::cell_place`) |
| P2's maximum health was a guess, the most seen on P1 | The mod did not know the game's own number | It reads the word the game's health bank reads (PAL 0x15EEA0) |
| Top and bottom: the weapon wheel and the air meter ran over the divider or off the picture | They were scaled by the half's width | One HUD scale for both layouts, and each box is fitted whole into its half (`logic::hud_scale`, `fit_box`) |
| The Trespasser's puzzle lost its top, which showed in both HUD strips | The strip's rows were always taken as HUD | While a puzzle is on, the whole picture is the puzzle's, drawn in its user's half only |
| No dark backing behind ammo, bolts and messages; puzzle disc and wheel too transparent; spent cells too solid | The port's 2D picture has no usable opacity, and the mod guessed it from brightness | The game's measured opacities are put back (`src/hud_picture.h`) |
| P2's ammo panel stayed up with the Wrench in his hands | It followed his selected weapon | It follows the game's own rule for P1's: the item in his hands, and whether it takes ammo |
| Pickup messages and prompts were cut by the divider | They stayed in the middle of the window | They are drawn whole in both halves |
| P1 under water tinted P2's half too, and too strongly | The game's tint is part of its one 2D picture | The tint is taken out of the picture and drawn at its own strength, over the half whose camera is under water |
| While P1 was down, P2's health showed as spent | P2's cells are copied from P1's, who then has no lit one | A lit cell is kept for that |
| “Player 1 is down” covered both players' HUD for five seconds | It was the port's notice, a card at the top's middle | While split, it is said at the bottom, as a join is. It goes when nobody is down |

[Five cells](docs/bugs/hud-cells5.png) · [Wheel, top and bottom](docs/bugs/hud-wheel-top-bottom.png) · [Puzzle, top and bottom](docs/bugs/hud-puzzle-top-bottom.png) · [P1 under water](docs/bugs/hud-water.png) · [A prompt](docs/bugs/hud-prompt.png)

**Left as it is.** Both health bars appear when either player is hit, since the game has one timer for them. Small glints the game draws in its 2D picture for P1's camera can show over the whole window. While P1 is under water, the game's fog for his camera also colours the distance in P2's half: that is the world's picture, not the HUD.

**Tests.** `hudwrench`, `hudcells5`, `hudcells8`, `hudwheel`, `hudpuzzle`, `hudair`, `hudmessage` in `tests/run_scenarios.py`; places and opacities in `tests/logic_test.cpp`. What the HUD looks like was judged from the scenarios' screenshots.

**Status.** Fixed. Full suite on 17 December 2026: 103 runs, all passed. After it only the speed of the picture recovery changed (its output compared equal on 300 pictures), and the HUD and water scenarios were run again.

# Earlier settings findings excluded from the gameplay pass

## BUG-15 — P2 keeps respawning beside P1 while both stand still

**Medium severity.** Affects a short distance limit. The launcher accepts 1 m.

1. Set **Max distance** to **1 m** and leave rope length at its default.
2. Start Novalis and press Start on controller 2.
3. Leave both sticks neutral for about six seconds.

**Observed.** The game recalled P2 five times during a 345-tick wait. Every join placed P2 at the same coordinates (164.00, 135.40, 60.00) with four health points. “Player 2 caught up” kept appearing.

**Expected.** P2 should stay beside P1 until someone moves. A recall should place P2 within the permitted distance or suppress further recalls until the players separate again.

[Game screenshot](docs/bugs/idle.png) · [Consecutive join and recall events](docs/bugs/idle-recalls.log.txt)

To reproduce from the project root with the release build and SDK path set in `SDK`, run

```sh
python3 tests/scenario.py --sdk "$SDK" --name qa_idle --pad '140-146:start' \
  --set rac1-splitscreen.max_distance=1 --script 'wait 345; shot idle; end' \
  --never 'player 2 left: distance limit'
```

**Root cause.** A join puts P2 on open ground behind P1, 1.4 to 1.8 m from him (`join` in `src/mod.cpp`). The distance recall measured against Max distance alone, so with a limit under that P2 was too far the moment he arrived. The recall waits a second after each join, which is why it came round once a second rather than every tick.

**Fix.** The recall's limit is at least where the join put P2 plus 1 m of walking (`logic::tether_limit`). For any limit of 3 m or more, nothing changes. With 1 m, P2 stays put while both stand still, and he is still brought back once the two walk apart.

**Verified.** In the game with Max distance 1 m: no recall in 345 ticks standing still (`idle1m`). P1 walks off and P2 is recalled once, then joins again beside him (`walk1m`). Unit test in `tests/logic_test.cpp`.

**Tests.** `idle1m`, `walk1m` in `tests/run_scenarios.py`.

**Status.** Fixed.

## BUG-16 — The pause menu reports an active rope as Off and a 9 m limit as 20 m

**Medium severity.** Players cannot tell which limits apply during play.

1. Set **Rope length** to **5 m** and **Max distance** to **9 m** before starting the game.
2. Join P2, then move P1 away until the blue rope appears.
3. Pause, open **Options → Split Screen**, and scroll down to **Max distance** without changing any settings.

**Observed.** The rope was visible in gameplay. The page showed **Rope length Off** and **Max distance 20 m**. The first run showed the incorrect rope value and a second run confirmed both values together.

**Expected.** Show **5 m** and **9 m** until the player changes them. Reserve **Off** for a disabled setting.

[Visible tether](docs/bugs/taut.png) · [Pause menu in the same run](docs/bugs/limits.png)

**Root cause.** The pause page offered fixed steps (rope Off, 10, 15 … 100 m; limit Off, 20, 30 … 100 m) and showed the nearest step to the value in use (`nearest()` in `src/mod.cpp`). A 5 m rope ties between Off and 10 m and the first wins. A 9 m limit is nearest to 20 m. The launcher accepts every whole metre from 0 to 100 for both settings.

**Fix.** The page's list holds the value in use among its steps (`with_value`), so it shows the launcher's 5 m and 9 m. Left and right step on from there: 5 m goes to 10 m or Off. Once a step is chosen, the odd value leaves the list the next time the page opens.

**Verified.** In the game with Rope length 5 m and Max distance 9 m: the page shows 5 m and 9 m. Right on the rope gives 10 m, left on the limit gives Off, and both are taken into play. The `menu` scenario (the presets) passes unchanged.

**Test.** `limits` in `tests/run_scenarios.py`.

**Status.** Fixed.
