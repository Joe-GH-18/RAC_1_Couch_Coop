# RAC 1 Split Screen: user stories (stage 1, for approval)

Status: **stage 1 approved 2026-12-13, stage 2 (US-22 to US-25) approved 2026-12-14; US-26 (stage 3) written 2026-12-14, awaiting approval; US-27 approved 2026-12-14.**

Decided 2026-12-13: **Option A**. Player 2 runs the game's own hero logic.

Target: OpenRAC 1.2.0, mod interface 1.42, SDK 1.42.3, Ratchet & Clank 1 (PAL tested; NTSC through a
per-disc table). Native C++ mod; a Luau script can't do this because it has no views, figures or
overlays.

---

## 0. What the SDK gives us (feasibility, so the stories are realistic)

OpenRAC has **no split-screen or second-hero feature**. The mod has to build both out of these
parts:

| Need | Building block in the SDK | Risk |
|---|---|---|
| Read a second controller | `on_pad` reports port 0 **and port 1** (the game's pad 1 and 2) | low |
| Draw a second camera | `on_views` (1.4): up to 4 extra pictures of the scene per frame, each with its own eye offset, field of view and size | **high**: a view is drawn from the scene the game built for **its own** camera. Objects the game culls for P1's camera may be missing in P2's picture when the players are far apart. `camera_visibility_bypass` (1.33) turns off the level's visibility culling for the game camera, which helps. |
| Put P2's picture on the screen | overlay (`on_overlay_phases` 1.31, `overlay_image` 1.41) or drawing directly with OpenGL (`graphics().gl_proc`) | **medium**: P2's half may lag P1's by one frame (~16 ms) |
| A visible Player 2 | `figure_create` (1.8): a moby that looks like Ratchet, animated by the mod. No logic and no collision of its own. Up to 8 per game | low |
| P2 moving through the level | **Option A:** run the game's own hero update (`rac1.player.update`) a second time each tick, with P2's state swapped in. This gives the full move set, but nobody has done it yet and it may turn out impossible.<br>**Option B:** the mod moves the figure itself: walk, run, jump, gravity and the ground from `collision_line` / `collision_triangles`. | A: **very high**, B: medium |
| Enemies reacting to P2 | `on_moby_update` + `hero_stand_in_as` (1.9/1.14): an enemy's update sees P2 as "the hero", chases him and hits him; the hit does **not** reach P1 | low (the online multiplayer mod uses the same mechanism) |
| World near P2 keeps running | `play_eyes` (1.9): mobys near P2 update even when they're off P1's camera | low |
| P2 hitting things | `figure_shot2` (projectile and effects; hits nothing by itself) + `moby_hit` (the mod posts the damage) | medium |
| P2's HUD | `hud_text_set`, overlay rectangles and text | low |

**Chosen approach: Option A.** Player 2 is a second Ratchet driven by the game's own
`Hero_Update`. Each tick the mod runs the hero update a second time, with P2's hero state, P2's pad
and P2's moby swapped in, and swaps P1's back afterwards. A short technical spike (**US-0**) goes
first, because everything else depends on it.

---

## Epic 0: Technical spike (goes first)

**US-0: Prove Option A.** As the developer, I want to show that a second hero can be updated by the
game's own code in the same tick as the first, so that the rest of the stories can be built on it.
- In Novalis, a second Ratchet runs, jumps and swings the wrench, driven by a scripted pad 2.
- P1 is unaffected the whole time: same position, health and state as without the mod.
- No crash or corruption over 5 minutes of play, a death and a level reload.
- A second view of the scene is shown as half of the screen.
- **Result:** a short report of what works, what doesn't, and which hero state has to be swapped.
  If Option A turns out not to work, I stop and come back to you before falling back to anything.

## Epic 1: Joining and leaving

**US-1: Drop in.** As Player 2, I want to press **Start on the second controller** while a level
is being played, so that I join and appear next to Ratchet.
- P2 spawns 1–2 m behind P1, on the ground.
- The screen switches to split screen within one second.
- A short notice tells both players "Player 2 joined".

**US-2: Drop out.** As Player 2, I want to leave (hold Select for 2 s), so that the game goes back
to normal single-player full screen.
- P2 disappears and the screen goes back to full screen.
- P1 is unaffected: same health, position and state.

**US-3: Vanilla when alone.** As a solo player with the mod installed, I want the game to behave
exactly like vanilla until a second player joins.
- No second controller and no join: no split, no extra cost, the same picture as without the mod.
- A setting "Enable split screen" (default on) switches the whole mod off.

---

## Epic 2: The split screen

**US-4: Two halves.** As both players, we want the screen split in two, each half showing a camera
that follows its own player.
- Setting **Layout**: *side by side* (default) or *top / bottom*.
- P1's half is the game's own camera (P1 keeps the full vanilla camera behaviour).
- P2's half has a follow camera behind P2, turned with P2's right stick.

**US-5: Correct shape.** As a player, I want each half to keep the correct proportions, so that
nothing looks stretched or squashed.
- Each half is drawn at its own size and aspect ratio, not as the full-screen picture squeezed.

**US-6: HUD per player.** As Player 2, I want my HUD to look identical to Player 1’s native HUD
so that I can read it the same way in either half of the screen.
- A thin divider line between the halves.
- P1's half: the game's HUD (health, bolts, ammo).
- P2's half shows P2's health, the shared bolt count and the ammo for P2's equipped item.
- Both HUDs use the same native icons, fonts, colours, backgrounds, sizes, spacing, animations
  and show/hide timing. Each element occupies the same relative position in its player's panel.
- Verify in both layouts with matching player stats. The two HUDs should look identical at the
  same scale. When stats differ, only the displayed values and corresponding indicators change.

**US-7: Full screen when it makes sense.** As both players, we want cutscenes, the pause menu, the
quick-select ring, shops, loading screens and ship flights shown full screen, so that nothing is
cut in half.
- The split comes back by itself once play resumes.

**US-8: Smooth enough.** As a player, I want split screen to run at a playable frame rate.
- Target: 60 fps on this PC with split active; it must never drop below 30.
- If P2's half lags by a frame, that is acceptable; tearing or flicker is not.

---

## Epic 3: Player 2 as a character

**US-9: Look.** As Player 2, I want to look like Ratchet but easy to tell apart.
- P2 is a second Ratchet model with a different tint (setting **P2 colour**, a few choices).
- P2 holds and shows the wrench or the weapon in use.

**US-10: Movement.** As Player 2, I want to move with the left stick, jump with Cross, and attack
with the wrench using Square, so that I can follow P1 through the level.
- P2 walks on the level's ground and can't walk through walls.
- Everything Ratchet can do on foot, because it is the game's own code: jump, double jump,
  crouch, long jump, ledges, the wrench and its combo.
- Equipped gadgets such as the Heli-Pack or Thruster-Pack may come along for free. That isn't
  promised; see Out of scope.

**US-11: Animation.** As Player 2, I want my animations to match what I do. They come from the
game's own animation logic, so they are the same as Ratchet's.

**US-12: Shooting.** As Player 2, I want to fire a weapon with Circle / R1.
- MVP: P2 fires the **weapon P1 currently has equipped**, through the game's own weapon logic in
  P2's hero update. The ammo is shared, or P2 shoots for free (setting).
- Later: P2 picks a weapon from P1's inventory with the D-pad.

---

## Epic 4: A shared world

**US-13: Enemies treat P2 as a player.** As Player 2, I want enemies to notice, chase and attack
me, so that I'm really part of the fight.
- Each enemy targets whichever player is closer.
- Enemies near P2 keep moving even when they're off P1's screen.

**US-14: P2 does damage.** As Player 2, I want my wrench and shots to hurt enemies and break
crates, so that I help clear the level.
- Bolts from crates and enemies P2 destroys drop as usual.

**US-15: P2 health and respawn.** As Player 2, I want my own health bar; when it runs out I respawn
next to P1 after 3 seconds, so that the game never ends because of me.
- P2 starts with P1's maximum health.
- P2 dying never kills P1 or reloads the level.
- P1 dying works as in vanilla. After P1 respawns at the checkpoint, P2 respawns beside him.

**US-16: Shared bolts.** As both players, we want bolts P2 picks up to go into the shared bolt
count.
- Health pickups (nanotech) heal whoever picks them up.

---

## Epic 5: Staying together

**US-17: Tether and catch-up.** As Player 2, I want to be pulled back to P1 when I fall into a pit,
get stuck or wander too far, so that I'm never lost.
- Setting **Max distance** (default 50 m since 2026-12-14; 30 m before). Past it, P2 is teleported next to P1.
- A fall out of the world, or into water or lava that kills, puts P2 back next to P1 and costs
  P2 one health point.
- A button (D-pad Down, held) warps P2 to P1 at any time.

**US-18: Travel together.** As both players, we want P2 to come along when P1 changes level (ship,
teleporter, death, loading a save).
- After the new level loads, P2 is placed next to P1 automatically.

---

## Epic 6: Input

**US-19: Separate controllers.** As both players, we want P1 on controller 1 (or the keyboard) and
P2 on controller 2, and neither may ever control the other.
- Pad 2's buttons never reach Ratchet.
- With no second controller, P2 can't join (no keyboard player 2 in the MVP).

---

## Epic 7: Saves and safety

**US-20: Vanilla saves.** As a player, I want my save files to stay normal Ratchet & Clank saves.
- The mod writes nothing of P2's into the memory card. Progress is P1's game.
- Removing the mod leaves every save working.

**US-21: Settings in the launcher.** As a player, I want the settings (enable, layout, P2 colour,
max distance, P2 ammo) in the launcher's Mods tab, and where possible in the pause menu's Options.

---

## Stage 2 (asked for 2026-12-14 after the first play with two controllers; approved)

**US-22: A rope between the players.** As both players, we want a visible rope between us when we
drift apart, like the tether in *Deadlocked*'s co-op, so that we stay together without a sudden
teleport.
- From **Rope length** (setting, default 35 m) a rope hangs between the two heroes, sagging while
  slack and straight once taut. Both halves show it, in the world (it passes behind walls).
- Taut, it holds P2: he can't walk further from P1, and P1 walking away drags him along.
- If he can't follow (stuck behind a wall, a pit between them), the rope stretches to
  **Max distance** (default 50 m), snaps, and P2 is teleported next to P1 as before.
- Feasibility: the rope is the mod's own 3D mesh (a prop, `prop_pose`), a few segments posed
  each frame along a sag curve; the hold moves P2 back onto the rope's reach after his update.
- *2026-12-14: built (Rope length 15 m at first, 35 m since the user found it far too short;
  Deadlocked publishes no figure, and its limit is a collar countdown, not a rope; 16 segments of `assets/rope.glb`, drawn added and
  tinted blue to red). Tested on Novalis: held at 14.99 m as P2 walked out; with a 6 m rope,
  dragged along at 5.99-6.00 m for 300 ticks as P1 walked away; seen in both halves.*

**US-23: The world around P2 is drawn.** As Player 2, I want to see everything near me (enemies,
crates, myself) wherever P1's camera looks.
- Today the game culls mobys for both halves from P1's camera: whatever is behind P1's camera, or
  beyond its draw distance in P1's direction, is missing from P2's half (P2 included).
- Wanted: each half shows what is around its own player. If the culling can't follow P2's camera,
  the reach is widened enough that P2's surroundings always show (at some frame-rate cost).
- Feasibility: the port reads the cull's inputs from game memory each frame (the near plane at
  the view context +0xA0, each moby's draw distance at +0x32); the mod can widen them.
- *2026-12-14: built. The near plane alone changed nothing; a moby's sphere and draw distance,
  widened after the level's tick and restored after the picture, do. Tested: P2 12 m behind P1's
  camera now shows in his half (missing before).*

**US-24: P2's camera is his own and feels like P1's.**
- P1's camera never moves P2's view: not P1's mouse or stick, not between ticks, not P1's camera
  effects. P2's view comes from P2's camera alone.
- P2's camera behaves like the game's own: the same field of view and its changes, turns that
  speed up and ease out, swinging behind him as he runs, the same height, distance and tilt, and
  it keeps out of walls.
- Feasibility: best by running the game's own follow camera for P2, as his hero update runs (a
  spike first); otherwise its behaviour measured from P1's camera and copied.
- *2026-12-14: built the second way.*
  - *The turn: the game's spring and the level's turn speed (both read from the level).*
  - *The tilt: eases to where the stick holds it.*
  - *The follow: trails while running, keeps its height in a jump (measured on P1's camera).*
  - *P1's interpolated camera between ticks: matched per frame.*
  - *Field of view: the game's, the same in both halves; RAC1 changes it only in cutscenes.*
  - *Left: P1's mouse turn ahead of the tick still nudges P2's half, which needs a port feature.*

**US-25: Every level.** As both players, we want P2 to steer right in every level.
- Fix found 2026-12-14: the camera's yaw the mod swaps for P2 is a level-1 address; each level's
  program has its own copy, so it must be relocated per level.
- *2026-12-14: done; the join logs the relocated address (0x167458 on Aridia, 0x166ed8 on
  Veldin) holding the camera's yaw.*

## Where every story stands (2026-12-14, evening)

Tested with scripted input on PAL (`tests/run_scenarios.py`: 21 scenarios and 9 weapons pass;
`tests/levels.py`: all 19 levels pass; `tests/play_session.py`). Not yet with two real controllers.

| Story | State | Evidence / what is left |
|---|---|---|
| US-0 | done | SPIKE_REPORT.md |
| US-1, US-2 | done | session test: join, recall, Select-held leave, rejoin; "Player 2 joined" notice in the screenshots |
| US-3 | done | setting `split`; alone, the mod only polls pad 2 each tick |
| US-4, US-5 | done | both layouts (session, menu scenario); halves at their own pixel size |
| US-6 | done | game's HUD strip per panel, P2's own health cells, shared bolts; the ammo panel is the weapon both fire. Person: compare the panels by eye |
| US-7 | done | pause, ring, vendor (phase 5), ship flight (scene, P2 hidden), loading; scenarios pause, vendor, ship |
| US-8 | done | measured 2026-12-14 (Rilgar 1080p 59.5 fps, solo 120); only on the real display |
| US-9 | done | tint; P2 holds his wrench and weapon (screenshots) |
| US-10 | done | the game's own hero code; demo walk/jump/wrench in all 19 levels |
| US-11 | done | head-look restored 2026-12-14 (copy of his joint records). Person: watch his head while idle |
| US-12 | done | 11 weapons hit (see README); Visibomb blocked for P2; Taunter/Decoy do no damage. P2's own weapon: US-27 |
| US-13 | done | listed enemy classes target the nearer player; enemies targeted P2 in 15 of 19 levels |
| US-14 | done | crate, peckbot, blaster, weapons scenarios; bolts drop (`bolts > 0`) |
| US-15 | done | p2death (killed by peckbots, back with full health), p1death (P2 joins again) |
| US-16 | done | bolts from P2's crates reach the shared count. Nanotech healing: code only, not scripted |
| US-17 | done | fall, rope, recalls, distance. Deaths in lava or water: not scripted |
| US-18 | done | travel and ship scenarios; P2 joins on arrival |
| US-19 | done | pad 2's Start/Select/Down never reach Ratchet. Person: two real pads (pin them, see README) |
| US-20 | done by design | the mod writes nothing to the card (the ship scenario saves while P2 plays) |
| US-21 | done | pause menu Split Screen page (menu scenario), launcher changes taken in while running |
| US-22 to US-25 | done | rope scenario; culling; camera; yaw relocated in all 19 levels |
| Out of scope: Clank, ships | P2 waits | P2 can't join while the hero is not Ratchet (Orxon); leaving and coming back mid-level not scripted |
| US-26 | awaiting approval | written 2026-12-14 |
| US-27 | done | wheel, p2menu and visibomb scenarios: P2 picks the Bomb Glove on his wheel and throws it while P1 keeps the Blaster; P2 opens the pause menu with Start and equips the Thruster-Pack, P1 keeps his. Person: how the drawn wheel looks and feels |

Not possible yet: NTSC (no NTSC disc data here to find and test its addresses; the mod refuses
NTSC with a message); P1's mouse turning P2's half between ticks (needs a port feature).

## Stage 3 (asked for 2026-12-14; awaiting approval)

**US-26: A springy rope.** As both players, we want the rope to give like a spring at its length
instead of stopping Player 2 dead, so that being held back feels like a pull, not a wall.
- Today the rope is a hard limit: a step of P2's past **Rope length** is cut off in the same tick,
  and P1 walking away drags P2 at a fixed 0.2 m a tick.
- Wanted: past Rope length the rope stretches and pulls back with a force that grows with the
  stretch. P2 running out goes a little past the length, slows down and is drawn back to it when he
  stops pushing. P1 walking away pulls P2 along smoothly: gently at first, harder the more it
  stretches.
- Damped: it settles without bouncing back and forth (no yo-yo).
- Unchanged: the rope snaps at **Max distance** and P2 is brought back beside P1. Where a wall
  stands between them it pulls nobody through the wall. Its colour goes from blue to red with the
  stretch. P1 is not slowed: he keeps the game's own control.
- Proposed setting **Rope stiffness**: soft / medium (default) / stiff, in the launcher and on the
  pause menu's Split Screen page.
- Feasibility: a spring with damping on P2, stepped once a tick after his update. Its pull (stiffness
  × stretch, less damping × his speed along the rope) moves him towards P1 across the ground,
  capped per tick. His own movement, states and animations stay the game's. A spike decides
  whether to push through his position (as the rope does today) or through his velocity in the
  hero struct (+0xE0), which would give the game's own momentum and slope handling.
- Tested by script: P2 runs straight out past the length (how far he overshoots, settling back to
  within 0.1 m of the length within 2 s of letting go); P1 walks away (P2 follows with no jumps
  and no swinging); the rope still snaps at Max distance.
- For a person: how it feels with two controllers, and which stiffness should be the default.

**US-27: Player 2 chooses his own weapon and gear.** (asked for 2026-12-14 after play; approved
with it: "add it as user story then continue to work") As Player 2, I want to pick my own weapon with
the weapon wheel and my own gear in the menu, so that I'm not stuck with whatever Player 1 holds.
- Today P2 fires whatever P1 has selected: the mod copies P1's selection into P2 each tick.
- **Weapon wheel:** holding Triangle on controller 2 opens the game's quick-select ring for P2,
  with his left stick choosing. What he picks is his selection only; P1's stays his.
- **Menu:** pressing Start on controller 2 while P2 is playing opens the game's pause menu, which
  controller 2 then steers. In it P2 equips his own gadgets, such as the Heli-Pack or the
  Thruster-Pack. Closing it gives both players their own choices back.
- Both use the inventory the players share: what P1 has bought or found. Ammo stays shared (or
  free for P2, setting P2 ammo).
- P2's HUD panel shows his own weapon's ammo, not P1's.
- Unchanged: P1's Start opens the menu for P1 as before. Select held still makes P2 leave, D-pad
  Down still brings him back.
- Feasibility: the selection is hero +0x2310, so P2 already has a copy of his own. What has to be
  found is where the ring and the menu keep their state (the hero struct, which the mod swaps, or
  globals) and which pad they read. A spike comes first.

## Out of scope for the first version (can become later stories)

- Online play (the existing Multiplayer mod covers that), and 3–4 players.
- P2 using gadgets: Swingshot, Hydrodisplacer, Grindboots on rails, Magneboots, Hoverboard races.
- Clank-only sections, Giant Clank, space combat and turret sections: these stay single-player
  full screen while P2 waits.
- P2 collecting gold bolts, skill points or story items: only P1 progresses the story.
- Keyboard + mouse for Player 2.
- Platforms other than Linux at first. CI builds Windows/macOS too, but they are only tested here
  on Linux.

## Definition of done (every story)

- `check_mod.py` clean, builds, smoke test loads.
- A `play_test.py` script that shows the story working (scripted pad-2 input, `expect` checks,
  screenshots).
- Anything a script can't check, such as how it feels to play with two real controllers, is
  listed for a person to test.
