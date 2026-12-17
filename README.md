# Split Screen

Experimental local co-op for Ratchet & Clank 1 on OpenRAC. Requires the PAL
disc and OpenGL. The current build has been tested with scripted input.

## Playing

- Press **Start on controller 2** during gameplay to join. Hold **Select on
  controller 2 for 120 gameplay ticks** (about two seconds at 60 Hz) to leave.
  P2 starts as a copy of P1’s hero, so he joins (and comes back from a recall
  or a fall) while P1 stands or walks on the ground: pressed while P1 jumps,
  swings or falls, he joins as soon as P1 lands.
- Move with the left stick and turn P2’s camera with the right stick.

P2’s camera is the game’s own camera, run a second time each tick for him with
his hero, his controller and his own copy of the camera’s memory. It behaves
exactly as P1’s: the same turn and tilt, following, walls, the level’s fixed
cameras, and **L1 (or L2) for first person**, with the game’s crosshair in the
middle of his half. His walking and aiming follow his own view. Each time he
joins or comes back, his camera starts behind him.
Between the game’s ticks the port draws the frames with P1’s camera part way to
the next tick. The mod takes both cameras as the tick leaves them and checks,
on each frame drawn, how far between ticks the port drew it, then places P2’s
view for that same moment. P1 turning his camera no longer moves P2’s half.
With **Responsive controls** on, the port also turns P1’s picture by his right
stick ahead of the tick, and P2’s half turned with it. While the split is on the
mod holds that latch between ticks (through the camera's own lock flag), so P1’s
picture turns at the tick, as with the option off. Remaining limit: with the
mouse, the port turns P1’s picture ahead of the tick by its own path, and P2’s
half twitches with it on fast flicks.
- Choose **Layout** in the launcher. P1 is on the left by default, or on top
  in **Top / bottom**. **Split screen sharpness** 0 (the default) draws each
  half at its exact size in the window, which is the sharpest and fastest
  option. Any other value draws at that fixed height and scales the halves to
  the window.
- The split needs OpenGL: in the launcher's settings, set the renderer to
  OpenGL. With Vulkan, P2 still plays but the screen stays whole (the log says
  so).
- With two controllers, pin each to its player in
  `~/.local/share/openrac/controls/global.ini` (ids from `devices.ini` beside
  it): `player1 = <id>, keyboard-fallback` and `player2 = <id>`. With the
  default `auto`, a controller pressed after the other sat idle for two
  seconds becomes player 1, so the players swap characters mid-game.
- The pause menu's **Options** page has a **Split Screen** page with the
  layout, P2’s colour and ammo, the rope’s length and stiffness and the max distance, which
  take effect at once and are kept in the launcher’s list, and **Bring Player
  2 back**. Changes made in the launcher while the game runs are taken in too.
- Disable **Split screen** to skip all gameplay hooks. Leave debugging settings
  off for normal play.

P2 spawns behind and beside P1 relative to the camera. If both ground checks
fail, P2 starts at P1’s position. Hold **D-pad Down** on controller 2 for one
second to catch up.

A rope ties the players together. From a few metres before **Rope length**
(default 35 m) a glowing blue tether appears between their waists. It hangs
while slack and goes straight once taut. Past its length it stretches like a
spring and pulls them together, both of them, harder the more it stretches,
and settles without bouncing:

- P2 running out leans a little past the length (about 2.5 m at Ratchet’s run
  with medium stiffness), pulls P1 a little after him, and is drawn back when
  he stops.
- P1 walking off is slowed and drags P2 after him.
- It is measured across the ground, so a jump or a fall doesn’t stretch it
  and one falling off a ledge doesn’t drag the other after him.
- **Rope stiffness**: soft, medium (default) or stiff. Softer lets them go
  further apart and settles more slowly.

Where a wall stands between one of them and where it would move him, it pulls
nobody: it stretches on, turning orange and red. At **Max distance** (default
50 m) it snaps and P2 is brought back beside P1. Both returns preserve P2’s health. Rope length 0, or one of Max
distance or more, turns the rope off. **Max distance: Off** removes the limit and the rope:
the players can be anywhere on the level apart (D-pad Down still calls P2 back). The game
updates only what is near P1, so enemies far from him may stand still, and P2’s half draws
only within the level’s draw distance. If P2 falls out of the world
(15 units down with no ground within 150 units below him), he returns
beside P1 with one health point less, or is down if that was his last point. **P2 colour** defaults to blue and is reapplied after the pause
menu. P2’s head-look and other joint manipulators are records in the hero
struct, which holds P1’s records when frames are drawn: after each of P2’s
updates the mod copies his chain of records into game memory of its own
(`guest_text` blocks) and his body is drawn through the copy.

P2 has his own weapon and gear, from the inventory both players share. When he
joins he holds what P1 holds. After that:

- **His weapon wheel:** hold Triangle on controller 2 and pick with the left
  stick. The game’s own quick select runs for him with his state swapped in,
  so what he picks is his selection only. He stands still while choosing, as
  P1 does. It is the game’s own wheel, icons, name and ammo included, shown in
  his half. (The game opens its wheel only for controller 1’s Triangle, so
  while controller 2 holds Triangle the mod presses it on controller 1’s report
  and swaps P2’s state in; controller 1’s Triangle always wins.) P1’s wheel
  shows in P1’s half the same way, and the split stays.
- **His pause menu:** press Start on controller 2 while he plays. The game’s
  pause menu opens and controller 2 steers it. While it is open his gear (his
  selected weapon, his back pack and the gadget slots beside it) stands in for
  P1’s. The Weapons and Gadgets pages show and change his, for example the
  Heli-Pack or the Thruster-Pack. When it closes, P1 gets his own back. P1’s
  own Start opens the menu for P1 as before.
- **His HUD:** his half shows the game’s own ammo panel for his weapon, icon and
  ammo; P1’s half shows P1’s. (The mod copies P1’s HUD element with P2’s item into
  a spare one and has the port draw it lower in the 2D picture, then shows it in
  P2’s HUD strip.)
- **The vendor:** P2’s Triangle beside a Gadgetron vendor opens its menu (the game’s own,
  full screen, with what is for sale and the shared bolts); either controller steers it, and
  Triangle leaves it. There his Triangle is for the vendor, not his weapon wheel. Not yet:
  P2 using the ship.
- **The world sees him:** doors, buttons, lifts and traps near P2 (and nearer him than P1)
  react to him as to P1. Scene triggers, story items, checkpoints, vendors and nanotech he
  does not need stay P1’s. For the update of the lift, platform or switch P2 stands on, the
  game sees his whole hero (where he stands, what he stands on, which way is up for him), so a
  lift that starts for its rider starts for him alone; a lift P1 rides stays P1’s. Tested:
  Novalis’s elevator, Oltanis’s elevator, step-on switch, moving platform and shuttle.
- **Magneboots:** P2 walks on magnetic ground as P1 does, with boots of his own; the rope and
  the fall checks leave a magnet walk alone (a wall or a ceiling is no fall).

P2 fires through the game’s own weapon code in his update. His shots are owned
by P1. The game counts a shot as the player’s only
when it names the hero’s moby or the gun in the hero’s hand; one naming P2’s
flew to the target and hit nothing. From each update in which P2 spends ammo
on, for 45 of his updates, the mobys his updates make get P1’s moby and P1’s
held items wherever their data names P2’s. The Bomb Glove’s bomb also checks
the hero’s throw in its own update while it is in his hand; P2’s bombs update
with his state swapped in, as his hero update does. Tested on peckbots and
crates: Blaster, Bomb Glove, Devastator, Pyrocitor, Mine Glove, Walloper,
Tesla Claw, Glove of Doom, RYNO, Suck Cannon and Morph-o-Ray. The Taunter and
the Decoy Glove fire for P2 but do no damage by design; the Drone Device did not
kill a peckbot in the test’s eight seconds. P2 can’t fire the **Visibomb**: its
missile flies from the game’s one camera, and fired by P2 it took P1’s half,
so while he has it selected controller 2’s Circle is held back. P2 **swings
with the Swingshot** from the targets in his own view (tested in Kerwan). The
Grindboots and Magneboots were tried but not confirmed by a test; the
Hydrodisplacer is not tested.

Both halves show the mobys the game drew this tick, and the game culls them
from P1’s camera. Each tick, after the level’s update and only until the
picture is taken, the mod widens every moby within its draw distance of P2’s
eye: a bounding sphere that holds P1’s camera, and a draw distance that reaches
it. The game’s logic never sees the change. P2 and what is around him then
show in his half, even behind P1’s camera. Limit: draw distances stop at the
level’s cap (500 m on Novalis).

The game’s HUD appears in both panels with individual health cells and a
shared bolt count, at the same size in both layouts. What belongs to one player
(the weapon wheel, the air meter, a puzzle, the tint under water) shows in his half
only; pickup messages and prompts show in both. Ammo is shared: each weapon’s count is the same for both
players. Select **P2 ammo** to share inventory
(default) or skip spending ammo on P2’s shots. Bolts, ammo, gold bolts and
nanotech P2 runs over are taken as by P1 (into the shared counts; nanotech heals
P2). Both have the same maximum health: when P1’s maximum rises (a nanotech
upgrade), P2 gains the same point at once. P2 rejoins
after a level rebuild. He respawns with the game’s own
maximum health (4, 5 or 8).

**Down and back:** whoever loses his last health point is down for 5 seconds,
with **BACK IN 5** counting down in his half, then comes back beside the other
with full health; the split stays. P1’s death is held while P2 is up (no
checkpoint, no level rebuild: he lies where he fell); P1 falling out of the
world is caught and he is hidden until he is back; P2 is hidden while down. If
both are down at once, the game’s own death follows and P2 joins again.

The pause menu, the vendor, cutscenes, the ship’s
flights and loading screens are full screen; the split comes back when play
resumes. P2 is hidden during cutscenes and flights, which are P1’s, and joins
beside P1 again after a level change or the game’s death (loading a save rebuilds
the level the same way, but that was not tested).

Where P1 is not Ratchet on foot, P2 waits: Clank’s own sections (a new game in
Orxon starts with one), Giant Clank, the ship’s flying sections (Pokitaru,
Gemlik Base, Drek’s Fleet) and the turrets, and the hoverboard races. The mod
tells them apart as the port’s touch controls do: the hero’s form (+0x20A4: 1
Clank, 2 Giant Clank), his moby’s class (Ratchet’s is 0, Clank’s 87, Giant
Clank’s 419) and his state (50 the ship or a turret, 62 and 107–111 the
hoverboard). P2 can’t join then, one who is playing leaves with a notice, and he
comes back with his health once Ratchet is back on foot. Tested: Orxon’s start as
Clank (`clank`), Quartu’s Giant Clank pad there and back, P2 rejoining
(`giant`), Gemlik Base’s ship section (`jet`) and Rilgar’s hoverboard race
(`hover`). The Hologuise’s disguise is still Ratchet: P2 stays (`holop1`), and
P2 can wear it himself (`holo`).

P2’s update now and then writes into P1’s moby instead of his own (a word at
+0x9C in Novalis, a byte at +0xA4 in Eudora, Pokitaru, Gemlik Base, Oltanis
and Kalebo III). After each of his updates the mod moves whatever changed in
P1’s moby to P2’s and puts P1’s back.

The game updates objects near both players. Selected enemy classes target the
closer player, provided another mod hasn’t claimed the moby update callback.
Story triggers stay on P1. `tests/levels.py` joins P2 in every level and lets
him run, jump and swing; enemy behaviour, pickups and hazards in each level
still need a person’s play. Both views use a one-frame delayed readback.
The HUD picture is uploaded again only when it changes.

## Building

```sh
python3 tools/fetch_sdk.py          # the SDK sdk.lock pins, into .sdk/ (the first time it fills in the hash: commit sdk.lock)
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
python3 .sdk/openrac-mod-sdk-*/tools/package_mod.py build/package/rac1_splitscreen    # dist/rac1-splitscreen-0.1.0-<platform>.zip
```

**Releasing.** Push the repository to GitHub and a tag `v0.1.0` (the
manifest's version). The workflow in `.github/workflows/build.yml` builds the
mod on Windows, Linux and macOS, and publishes on that release
`rac1-splitscreen-0.1.0-<platform>.zip` for each, `rac1-splitscreen-0.1.0.zip` with all of them,
and `SHA256SUMS`. Players then paste the repository's address in the
OpenRAC launcher's Mods tab (**Add from a link**): it shows the mod, downloads
the archive for their computer, checks it against `SHA256SUMS`, and offers
updates when you release a newer version. Nobody needs a compiler but you.

The interface, the manifest and the conventions are in
[docs/port/MODS.md](https://github.com/OpenRAC/OpenRAC/blob/master/docs/port/MODS.md)
(`docs/MODS.md` in the SDK).

## Gameplay checks

After a release build, run the session test with a local OpenRAC installation
and the OpenRAC modding test driver. Pass its location with `--driver` if
it lives outside `~/.claude/skills/openrac-modding/scripts/`.

```sh
python3 tests/play_session.py --sdk /path/to/sdk --layout top_bottom --travel
python3 tests/play_session.py --sdk /path/to/sdk --layout side_by_side
```

The scenarios cover what the session leaves out: P2 breaks crates with the
Blaster, the wrench and the Walloper, shoots and wrenches a peckbot dead and
is hurt by it, is killed by peckbots and comes back after 5 seconds, falls out
of the world; P1 dies or falls into a pit and comes back beside P2; both down
is the game’s death; the pause menu, the vendor and a ship flight
go full screen and back; the pause menu’s Split Screen page changes settings
and brings P2 back; the springy rope stretches as P1 walks off and as P2 runs
out, and settles back at its length. `run_scenarios.py` lists them
all. `recalls` (55 recalls a second apart) and the weapons (`w<item>`, or
`weapons` for all) run only by name. `tests/levels.py` plays P2 in each of the
19 levels.

```sh
python3 tests/run_scenarios.py --sdk /path/to/sdk            # all but recalls and the weapons
python3 tests/run_scenarios.py --sdk /path/to/sdk recalls weapons
python3 tests/levels.py --sdk /path/to/sdk                   # every level, about 30 minutes
```

`tests/scenario.py` runs one scenario with your own pad-2 script, settings and
expected log lines. `debug_p2_place` places P2 beside the nearest moby of a
class (`near:500`), on open ground a distance from one facing it (`near:500:4`),
ahead of P1’s camera (`ahead:8`) or below P1 (`below:40`); `debug_p1_place`
moves P1 the same way, as a control. The fixture’s `give` setting hands P1 an
item at tick 60 (15: the Blaster). In tests the mod logs every hit the game
posts and each new Blaster bolt’s heading. When the desktop does not map new windows, a nested X
server (`Xephyr :5 -ac &` then `DISPLAY=:5`) runs the tests with software GL.
Behaviour is unchanged there, but frame rates are meaningless.

The test builds a separate pad fixture, loads it before the production mod,
and runs with a scratch card. It checks the ordered session events, P1’s HP,
bolts and optionally travel to Aridia. Check the screenshots for the divider,
P2 colour, correct HP per panel and an unobstructed solo view after leaving.
Real pad detection, stick feel and unplugging still need physical testing.

## Performance check

Set `debug_perf` to 1 to log a `perf:` line every 600 frames, with or without
the split. Each line shows frames a second, mean and worst frame time, the
mod's read-back time, and how often the HUD picture was uploaded. Add more bits
to switch individual parts off: 2 keeps the level's culling, 4 skips read-back,
8 skips the 2D view, 16 never smooths, 32 requests no views and 128 draws the
HUD as one quad. 65536 gives P2 the mod's old hand-made camera instead of the
game's, and 131072 places P2's half between ticks by the mod's clock alone, as
before, instead of by the port's own moment for the frame, which the mod reads
from the game's executable (both for comparison). On a vsynced 120 Hz screen, frame rates step between 120, 60
and 40, so the steps matter more than the "port" column.

Measured on 2026-12-14 on a GTX 1080 with a 120 Hz screen, PAL, standing still
with P2 joined:

| Level, picture size | Before (720 lines, smoothed) | Now (window pixels) |
|---|---|---|
| Rilgar, 640x480 test window | 57 fps | 87 fps |
| Kerwan top / bottom, 640x480 | 58 fps | 104 fps |
| Rilgar, 1387x1040 window | 48 fps (1040 lines, smoothed) | 59.5 fps |

Solo play runs at 120 fps. Most of the old cost came from the port generating
mipmaps for the two new world pictures every frame.
