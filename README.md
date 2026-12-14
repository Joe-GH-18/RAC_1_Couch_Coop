# Split Screen

Experimental local co-op for Ratchet & Clank 1 on OpenRAC. Requires the PAL
disc and OpenGL. The current build has been tested with scripted input.

## Playing

- Press **Start on controller 2** during gameplay to join. Hold **Select on
  controller 2 for 120 gameplay ticks** (about two seconds at 60 Hz) to leave.
- Move with the left stick and turn P2’s camera with the right stick.

P2’s camera is his own. It turns at the level’s own speed through the game’s
spring on the stick; its tilt eases to where the stick holds it and settles
back when let go. It trails him as he runs, as P1’s trails Ratchet, and keeps
its height through a jump. It keeps the game’s field of view, which only
cutscenes change. Between the game’s ticks the port draws the frames with
P1’s camera part way to the next tick. The mod places P2’s view for the same
moment from both cameras, so P1’s camera no longer moves P2’s half.
Remaining limit: with the mouse, the port turns P1’s picture ahead of the
tick and P2’s half turns with it until the tick catches up (a slight twitch
on fast flicks). Only a port feature (views placed in the world, not relative
to the game’s camera) would remove it.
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
- Disable **Split screen** to skip all gameplay hooks. Leave debugging settings
  off for normal play.

P2 spawns behind and beside P1 relative to the camera. If both ground checks
fail, P2 starts at P1’s position. Hold **D-pad Down** on controller 2 for one
second to catch up.

A rope ties the players together. From a few metres before **Rope length**
(default 15 m) a glowing blue tether appears between their waists. It hangs
while slack and goes straight once taut. Taut, it holds P2: he can’t walk
further out, and when P1 walks away he is pulled after him (at most 0.2 m a
tick, across the ground; a fall swings him in under P1). Where a wall stands
between them it only holds him, and it stretches, turning orange and red, as
P1 goes on. At **Max distance** (default 30 m) it snaps and P2 is brought back
beside P1. Both returns preserve P2’s health. Rope length 0, or one of Max
distance or more, turns the rope off. If P2 falls out of the world
(15 units down with no ground within 150 units below him), he returns
beside P1 with one health point less, or respawns after 3 seconds if that was
his last point. **P2 colour** defaults to blue and is reapplied after the pause
menu. P2 is drawn without the game’s head-look and joint manipulators
between his updates: those records belong to P1 when frames are drawn.

P2’s shots are owned by P1’s moby. The game counts a shot as the player’s
only when its owner is the hero’s moby; one owned by P2’s moby flew to the
target and hit nothing. After each update in which P2 spends ammo, the mobys
new since then get P1’s moby wherever their data names P2’s. Tested with the
Blaster on crates and a peckbot; the other weapons’ shots are untested.

Both halves show the mobys the game drew this tick, and the game culls them
from P1’s camera. Each tick, after the level’s update and only until the
picture is taken, the mod widens every moby within its draw distance of P2’s
eye: a bounding sphere that holds P1’s camera, and a draw distance that reaches
it. The game’s logic never sees the change. P2 and what is around him then
show in his half, even behind P1’s camera. Limit: draw distances stop at the
level’s cap (500 m on Novalis).

The game’s HUD appears in both panels with individual health cells and a
shared bolt count. Ammo currently mirrors P1’s native panel. Select **P2 ammo**
to share inventory (default) or skip spending ammo on P2’s shots. P2 rejoins
after a level rebuild and returns after
180 gameplay ticks at zero HP. The mod uses the highest P1 health seen so far
(minimum 4) as the respawn value. A save loaded below its upgraded maximum
may give P2 fewer HP until P1 heals.

The game updates objects near both players. Selected enemy classes target the
closer player, provided another mod hasn’t claimed the moby update callback.
Story triggers stay on P1. Enemy behaviour, pickups, hazards and progression
still need testing across levels. Both views use a one-frame delayed readback.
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
Blaster and the wrench, shoots and wrenches a peckbot dead and is hurt by it,
falls out of the world, and the pause menu goes full screen and back.
`recalls` (55 recalls a second apart) runs only by name:

```sh
python3 tests/run_scenarios.py --sdk /path/to/sdk            # all but recalls
python3 tests/run_scenarios.py --sdk /path/to/sdk recalls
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
HUD as one quad. On a vsynced 120 Hz screen, frame rates step between 120, 60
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
