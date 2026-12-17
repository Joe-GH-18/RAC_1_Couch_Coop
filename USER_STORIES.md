# RAC 1 Split Screen: user stories (stage 1, for approval)

Status: **stage 1 approved 2026-12-13, stage 2 (US-22 to US-25) approved 2026-12-14; US-26 approved 2026-12-14 (P1 slowed too); US-27 approved 2026-12-14; stage 4 (US-28 to US-31) approved 2026-12-14; US-32 and US-33 asked for by the user 2026-12-14.**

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
| US-6 | done | game's HUD strip per panel, P2's own health cells, shared bolts, his own ammo panel (BUG-3). Compared by eye on screenshots of both layouts on 2026-12-17: the faults found are BUG-24 in BUGS.md, fixed (hud* scenarios) |
| US-7 | done | pause, ring, vendor (phase 5), ship flight (scene, P2 hidden), loading; scenarios pause, vendor, ship |
| US-8 | done | measured 2026-12-14 (Rilgar 1080p 59.5 fps, solo 120); only on the real display |
| US-9 | done | tint; P2 holds his wrench and weapon (screenshots) |
| US-10 | done | the game's own hero code; demo walk/jump/wrench in all 19 levels |
| US-11 | done | head-look restored 2026-12-14 (copy of his joint records). Person: watch his head while idle |
| US-12 | done | 11 weapons hit (see README); Visibomb blocked for P2; Taunter/Decoy do no damage. P2's own weapon: US-27 |
| US-13 | done | listed enemy classes target the nearer player; enemies targeted P2 in 15 of 19 levels |
| US-14 | done | crate, peckbot, blaster, weapons scenarios; bolts drop (`bolts > 0`) |
| US-15 | done | replaced by US-34 for the deaths (p2death, p1death) |
| US-16 | done | bolts from P2's crates reach the shared count. Nanotech healing: code only, not scripted |
| US-17 | done | fall, rope, recalls, distance. Deaths in lava or water: not scripted |
| US-18 | done | travel and ship scenarios; P2 joins on arrival |
| US-19 | done | pad 2's Start/Select/Down never reach Ratchet. Person: two real pads (pin them, see README) |
| US-20 | done by design | the mod writes nothing to the card (the ship scenario saves while P2 plays) |
| US-21 | done | pause menu Split Screen page (menu scenario), launcher changes taken in while running |
| US-22 to US-25 | done | rope scenario; culling; camera; yaw relocated in all 19 levels |
| Out of scope: Clank, ships | P2 waits | P2 can't join while the hero is not Ratchet (Orxon); leaving and coming back mid-level not scripted |
| US-26 | done | rope scenario: P1 walking off stretches it to 6.8 m on a 6 m rope and drags P2, it settles at 6.00; P2 running out leans 2 m past and pulls P1, drawn back in 1.5 s. Host simulation: no bounce. Measured across the ground (falls don't drag). Person: which stiffness feels right |
| US-28 | partly | Swingshot works: swing scenario (P2 fires at a Kerwan versatarget, states 44 then 45, carried 10 m). Fixed on the way: P2 shared P1's arm-pose manipulator (copied at the join), and a join while P1 jumped crashed the game in P2's first update; now P2 has his own (kept between his leaves, as the level's pool is small) and joins when P1 stands or walks (swingjoin scenario). Grindboots: a jump at a Rilgar class-679 moby was not a rail; untested. Magneboots untested. Person: grind and magnetic walls |
| US-31 | replaced | by US-32: the wheel is the game's own, icons and all |
| US-32 | done | wheel scenario: controller 2's Triangle opens the game's own wheel (the mod adds Triangle to controller 1's report and swaps P2's hero, pad and aux into its update and his hero into its draw); it shows in P2's half at his HUD's scale, with the icons, the item name and ammo; P2 picks the Bomb Glove, P1 keeps the Blaster. Person: how it feels on a real second pad |
| BUG-1 | done | Not reproduced with the wheel or the pause menu (both1, menuw: both fire their own). Found and fixed with P1 on another weapon: P2's Mine Glove mines (74) and Decoy Glove decoys (203) read the hero's throw in their own update and were made again every tick; they now update with P2's state as his bombs did; a shot's owner reference is P1's moby, not P1's different gun. Tests: bothswitch, diffmine; w10..w23 kept. Person: say which weapon pair still fails, if any |
| BUG-2 | done | p2flames scenario: the two flames (class 167) P2's update makes with the pack were taken away by their own update (P1's pack is another); they now update with his state, stay alive and are drawn while he glides (state 14) |
| BUG-3 | done | p2ammo scenario: P2's half shows the game's own ammo panel with his weapon's icon and ammo (a copy of P1's HUD slot with P2's item, moved by rac1_ammo_panel_offset to a spare part of the 2D picture and shown in his HUD strip); P1's half keeps his |
| BUG-4 | done | p2double, p1double: P2's double Triangle reached controller 1's pad struct; P1's hero update no longer sees that Triangle's release and tap records. P1's own double tap still works |
| BUG-5 | done | The port's late camera latch (responsive controls) turned the picture's camera by controller 1's stick between ticks, and P2's view is relative to it. While split, the mod holds the follow camera's lock flag between ticks (the game's own turn is unchanged): p1cam. Person: needs a real controller (the latch reads the physical pad); P1's camera turns at the tick rate while split |
| US-34 | done | p1death (last hit: held down, no reload, back beside P2 with full health), p1pit (falls out of the world: caught, hidden, back beside P2), p2death (hidden 5 s, back beside P1, the split stays), bothdown, bothdown2 (both down: the game's death, P2 joins again) |
| US-35 | done | 'BACK IN N' in the middle of the fallen player's half (p1death and p1pit shots) |
| US-36 | partly | Vendor done: p2vendor (P2 beside the vendor presses Triangle: the game's own vendor menu opens through rac1.vendor.open_menu, with the vendor's full list; both controllers steer it; his Triangle closes it, the split comes back); vendor (P1's own, unchanged). Ship open: in a test's new game no ship stands on the pad (the landing is skipped) and P1's Triangle there does nothing either, so how the game opens the planet select is not found yet. Person: try P2's Triangle at the vendor; the ship needs a save where the ship is usable |
| BUG-6 | done | The game's Magneboots flag and magnet walk work for P2 as for P1 (Oltanis's magnetic strip: flag +0x308, gravity mode 1, state 63). What the mod did wrong: P2 shared P1's boots moby (+0x10E0: the ground update allows the walk only while it is the worn Magneboots, class 0xAD), so both updates moved P1's boots and P2's feet had none; and its own fall checks (P2's and P1's) and the rope measured down and across in the world's frame, which a walk on a wall or upside down breaks. Now P2 gets his own boots, and neither check nor the rope acts in a magnet walk. Test: magnet. Person: a magnetic wall or ceiling with both players (no test spot found for one) |
| US-37 | done | Max distance Off (0) in the launcher and the pause menu's Split Screen page: no distance return, no rope; D-pad Down still calls P2 back. nolimit (P2 60 m ahead stays), limit (the control: at 50 m he is brought back) |
| BUG-7 | done | p2door: a Novalis sliding door opens for P2 alone. p2elevator: Novalis's elevator carries him. p2lift: Oltanis's elevator (class 685) starts for P2 alone and carries him up, P1 stays put (control: with stand-ins off it never starts). p2switch: an Oltanis step-on switch is pressed by him. p2platform: an Oltanis moving platform carries him. The moby he stands on sees his whole hero for its update (it read more than where he is: what he stands on, +0x30C/+0x30E, his up); a lift P1 rides stays P1's. Found: in a test's new game Oltanis's elevator lies upside down and starts for neither player (it wants the rider's up along its own), so the test turns it upright. Person: Gorda City's elevator with P2 alone in a save where P1 can ride it |
| US-33 | done | p1wheel scenario: P1's wheel opens in his half, the split stays; after the pause menu the split is back at once (pause, p1wheel, p2menu). Person: if the split still goes after unpausing, say when |
| US-29 | done | scenarios nanotech (P2 healed 2 -> 3), ammocrate (his bolts; ammo into the shared count), gold (gold bolt taken 76 m from P1), upgrade (P1's maximum 4 -> 5: P2 3 -> 4 at once). A real vendor purchase untested (Orxon) |
| US-30 | done | keep scenario: Bomb Glove and Thruster-Pack picked, ship to Aridia, he arrives with both and his health. Cleared at the title (a loaded file starts him as P1's copy) |
| US-27 | done | wheel, p2menu and visibomb scenarios: P2 picks the Bomb Glove on his wheel and throws it while P1 keeps the Blaster; P2 opens the pause menu with Start and equips the Thruster-Pack, P1 keeps his. Person: how the drawn wheel looks and feels |
| BUG-8 | done | fovzero, fovown: P2's half keeps the game's own field of view while the game's changes (a zoom, a scene's camera) instead of taking P1's; the blend between ticks uses the tick's scheduled time, as the port does. Person: at high frame rates, turn P1's camera fast and watch P2's half |
| BUG-9 | done | descent: P1's death descent (Orxon's pits) while P2 is up is held as a death on his feet, he comes back beside P2, no level reload; descentalone: with P2 down it is the game's own |
| BUG-10 | done | holo: P2 puts on the Hologuise and takes it off by switching weapon: he gets his own moby back (the game gave him Player 1's, the crash); his camera no longer pulls inside his disguise. holop1: P1 in the disguise is still Ratchet, P2 stays |
| US-38 | done | clank (Orxon's start as Clank: P2 waits), giant (Quartu: P1 turns into Giant Clank, P2 leaves and waits, Giant Clank punches, walks back onto the pad and turns small: P2 joins again), jet (Gemlik Base: a trigger box starts the ship's flying section, P1 flies full screen, P2 waits), hover (Rilgar: P1 steps onto the board, the race runs full screen with laps and places, P2 waits). Found on the way: in the ship and the hoverboard race the hero is still class 0, so P2 stayed in, was pulled 190 m by the rope and fell out of the world; the mod now tells these sections apart as the port's touch controls do. Not scripted: the end of a race or a ship section (P2's return there), Pokitaru's and Drek's Fleet's ship sections, Kalebo III's race |

Not possible yet: NTSC (no NTSC disc data here to find and test its addresses; the mod refuses
NTSC with a message); P1's mouse turning P2's half between ticks (needs a port feature).

## Stage 3 (asked for and approved 2026-12-14)

**US-26: A springy rope.** As both players, we want the rope to give like a spring at its length
instead of stopping Player 2 dead, so that being held back feels like a pull, not a wall.
- Today the rope is a hard limit: a step of P2's past **Rope length** is cut off in the same tick,
  and P1 walking away drags P2 at a fixed 0.2 m a tick.
- Wanted: past Rope length the rope stretches and pulls back with a force that grows with the
  stretch. P2 running out goes a little past the length, slows down and is drawn back to it when he
  stops pushing. P1 walking away pulls P2 along smoothly: gently at first, harder the more it
  stretches.
- **Both feel it** (decided 2026-12-14): the pull works on both ends, so P1 is slowed too. He
  walks off more slowly while dragging P2, and P2 running out slows him.
- Damped: it settles without bouncing back and forth (no yo-yo).
- Unchanged: the rope snaps at **Max distance** and P2 is brought back beside P1. Where a wall
  stands between them it pulls nobody (it doesn't hold P1 there either, so it can stretch on and
  snap). Its colour goes from blue to red with the stretch.
- Proposed setting **Rope stiffness**: soft / medium (default) / stiff, in the launcher and on the
  pause menu's Split Screen page.
- How it is built: a spring with damping, stepped once a tick after both updates. The pull
  (stiffness × stretch, plus damping × how fast they move apart) is shared equally and moves each
  of them towards the other across the ground, capped per tick and never past the rope's length.
  Their own movement, states and animations stay the game's.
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

## Stage 4 (written and approved 2026-12-14)

**US-28: Player 2 uses the traversal gadgets.** As Player 2, I want the Swingshot, the Grindboots
and the Magneboots to work for me, so that I can follow Player 1 across gaps, along rails and up
magnetic walls instead of being recalled.
- Today it is untested for P2. Where he can't follow, he holds D-pad Down to come back, or the
  rope snaps.
- Wanted: P2 swings from the same targets as P1 with his own Circle, grinds rails he jumps on,
  and walks magnetic surfaces. Each uses the inventory both share.
- Feasibility: P2 runs the game's own hero update, so these may partly work already. What they
  look at (the nearest swing target, the rail under him) may be found from P1's position or from
  globals the game keeps for one hero. A spike comes first: each gadget is tried for P2 in a
  level that has it, and what fails gets the treatment the weapons got (his state swapped in
  for the code that reads the hero).
- Tested by script per gadget: P2 swings across or grinds along, and his position shows he did.
- For a person: how it feels, and any gadget the spike shows can't be done for him.

**US-29: Player 2's pickups count.** As Player 2, I want what I pick up to count, so that we
both collect.
- Bolts, ammo and nanotech P2 runs over go into the shared counts. Nanotech heals P2.
- (Asked 2026-12-14.) Ammo is one count per weapon for both players, like the weapons themselves.
  (The launcher's "P2 ammo: Free" stays as an option, off by default.)
- (Asked 2026-12-14.) Both have the same maximum health: when a nanotech upgrade is bought,
  P2 gets it too, at once.
- Gold bolts and skill points P2 earns count for the save as if Player 1 had earned them.
  Story items and infobots stay Player 1's (they start scenes).
- Feasibility: pickups check how near the hero is, the one hero, so today P2 walks through them
  (spike to confirm). The fix is the one the Bomb Glove got: near P2, a pickup's update runs with
  his state swapped in.
- Tested by script: P2 walks over bolts and a nanotech box after a hit. The bolt count rises and
  P2's health comes back.

**US-30: Player 2 keeps his choices.** As Player 2, I want my weapon, pack and health to stay mine
when we travel to another planet or load a save, so that I don't start over as a copy of Player 1.
- Today, when he joins again after a level load, P2 gets a copy of P1's state: P1's weapon and pack.
- Wanted: he joins again with the weapon and pack he had (if still owned) and the health he had.
- Feasibility: the mod remembers his choice words (the gear words of US-27) and his health
  through the load, and puts them back after the join's copy. Keeping it across quitting the
  game would need save data (`save_data_set`). That part is proposed as optional.
- Tested by script: P2 picks the Bomb Glove and the Thruster-Pack, the ship travels, and he
  arrives holding both.

**US-31: Player 2's wheel with the game's icons.** As Player 2, I want my weapon wheel and ammo
box to look like the game's, so that the two players' HUDs match.
- Today they are drawn as text boxes (US-27).
- Wanted: the game's own item icons in the ring and beside his ammo count.
- Feasibility: uncertain. The overlay draws only the mod's own pictures, so the icons would have
  to come from the game's HUD sprites (UI_IconFrame / UI_DrawSprite) or be read from the
  player's game data at runtime. A spike decides; if neither works, the text boxes stay.

## Stage 5 (asked for by the user, 2026-12-14)

**US-32: Player 2's weapon wheel is the game's own.** As Player 2, I want my weapon wheel to look
and work exactly like Player 1's, so that both players pick weapons the same way.
- Today (US-27) it is drawn by the mod as text boxes.
- Wanted: the game's own quick-select wheel (its slot boxes, the item icons, the highlighted
  slot, the item's name and ammo in the middle, its fade in and out), in Player 2's half, steered
  by controller 2's left stick, picking for him only.
- How: the game opens and draws its wheel only while controller 1 holds Triangle. While
  controller 2 holds it (and controller 1 does not) the mod adds Triangle to controller 1's
  report, so the game opens its own wheel, and makes it his: its update runs with his hero, pad
  and aux swapped in, its draw with his hero. The overlay cuts the wheel out of the game's 2D
  picture and shows it in his half at his HUD's scale. Controller 1's Triangle always wins.
- Tested by script: controller 2 opens it, picks the Bomb Glove; screenshot shows the game's wheel
  in his half; P1 still holds the Blaster.

**US-33: The split screen stays.** As either player, I want the split screen to stay when Player 1
opens the weapon wheel and to come back at once after the pause menu, so that Player 2 is never
left without his view.
- Today Player 1's wheel turns the whole window into his view until it closes.
- Wanted: Player 1's wheel shows in his own half (as US-32 does for Player 2); the pause menu is
  still full screen (it is one menu for one player at a time), and as it closes both halves are
  back on the first frame of play.
- Tested by script: P1 opens his wheel (the log names his half, never P2's); P1 pauses and
  resumes and a screenshot 3 ticks later shows both halves.

## Stage 6 (asked for by the user, 2026-12-14 evening): bugs and stories

**BUG-1: Player 2's weapon stops working when both players switch weapons.** Seen by the user
with two controllers: after both picked another weapon, Player 2's did not fire.
- Wanted: each player fires the weapon he picked, whatever the other picked, before or after.
- Test (`bothswitch`): P2 picks the Bomb Glove on his wheel, P1 switches to the Devastator; both
  fire; each shot takes its own weapon's ammo and is made by its own player.

**BUG-2: Player 2's Thruster-Pack has no flames.** When P2 wears the Thruster-Pack, its two
flames are not drawn.
- Wanted: his flames as Player 1's, at his back, while he boosts or glides.
- Test: P2 equips the Thruster-Pack in his pause menu and jumps; the flames' draw runs for his
  pack (log) and the screenshot shows them.

**BUG-3: Player 2's ammo display shows Player 1's weapon.** The weapon panel at the top of his
half (icon and ammo) is Player 1's, since the HUD is drawn once.
- Wanted: the panel in his half shows his weapon's icon and its ammo, as the game shows Player 1's.
- Test: P1 holds the Blaster, P2 the Bomb Glove; screenshot shows each panel with its own weapon.

**BUG-4: Player 2's double Triangle switches both players' weapons.** Tapping Triangle twice
(the game's quick switch to the last weapon) on controller 2 also switches Player 1's weapon.
- Wanted: P2's double tap switches only his own weapon; P1 keeps his.
- Test (`p2double`): P1 holds the Blaster, P2 the Bomb Glove after switching from the Blaster;
  P2 taps Triangle twice; P2 holds his last weapon again, P1 still the Blaster.

**BUG-5: Player 1's camera turns Player 2's camera.** When P1 turns his camera with the right
stick, P2's camera turns with it.
- Wanted: each camera turns only with its own player's right stick.
- Test (`p1cam`): P1 holds the right stick to one side for a second while P2 stands still; P2's
  camera angle (log) stays as it was, P1's changes.

**US-34: Whoever dies comes back beside the other.** As either player, I want to come back after
5 seconds where my partner is when I lose my last health point, so that one death never ends
the game for both.
- Replaces US-15's "P1 dying works as in vanilla" and its 3 seconds: while the other player is
  alive, a death of either is not the game's death (no level reload, no checkpoint).
- The fallen player is out of play for 5 seconds (no input, not hit; Player 2 and a Player 1
  who fell out of the world hidden, a Player 1 killed by a hit lying where he fell), then appears
  beside the other with full health. His half keeps showing (the split stays).
- If both are down at once, the game's own death follows (the level is made again) and Player 2
  joins beside Player 1 as now.
- Instant deaths (a pit, a crusher) count the same as a last hit.
- Tested by script: P1 is killed while P2 lives: no level reload, P1 back beside P2 after 5 s with
  full health; P2 is killed: back beside P1 after 5 s; both killed: the level is made again.

**US-35: A respawn timer.** As the player who fell, I want to see how long until I am back, so
that I know what is happening.
- In the fallen player's half: a countdown from 5 in the middle of his half, in the game's
  style, until he is back.
- Tested by the US-34 scenarios' screenshots.

## Stage 7 (asked for by the user, 2026-12-14 evening)

**US-36: Player 2 uses things with Triangle.** As Player 2, I want Triangle to work for me where
the game shows its Triangle prompt (the Gadgetron vendor, Ratchet's ship), so that I can open the
vendor or fly us somewhere without handing the pad to Player 1.
- Near a vendor or the ship, controller 2's Triangle does what controller 1's does there: the
  vendor's menu opens (full screen, shared bolts and items, as for Player 1; either controller
  steers it), the ship's planet select opens and the flight is both players' (P1's ship, P2
  joins at the arrival).
- Elsewhere controller 2's Triangle still opens his weapon wheel (US-32), and near a vendor or
  the ship it no longer opens it.
- Tested by script: P2 stands at the Novalis vendor and presses Triangle: the vendor menu opens;
  P2 at the ship: the planet select opens (or the flight starts).

**BUG-6: Player 2's Magneboots don't hold him.** On a magnetic surface P2 does not walk as
Player 1 does with the Magneboots.
- Wanted: P2 walks on magnetic walkways (walls, ceilings) as Player 1 does when both own them.
- Test: P2 on a magnetic walkway in a level that has one (Orxon/Hoven/Gemlik), with the
  Magneboots given: his up follows the surface (state, position across ticks), no fall.

**US-37: No distance limit.** As the players, we want to switch the distance limit off, so that
we can go anywhere on the level apart.
- A setting (launcher and the pause menu's Split Screen page): **Max distance: Off**. Off: P2 is
  never brought back for distance, and the rope is off too (its length counts only with a limit).
- D-pad Down held still calls P2 back by hand.
- Limit to say: the game updates only what is near Player 1 (enemies far from him may stand
  still), and P2's half draws only within the level's draw distance from his camera.
- Tested by script: Max distance Off, P2 placed 150 m away: no "distance limit" return.

**BUG-7: the world does not react to Player 2.** Doors, buttons, platforms that move when stood on
and other triggers react to Player 1 only.
- Wanted: such things react to Player 2 as to Player 1 (scenes, story items and checkpoints stay
  Player 1's).
- Test: P2 alone at a door, far from P1: it opens.

## Stage 8 (asked for by the user, 2026-12-14 night and 2026-12-15)

**BUG-8: Player 1's camera effects reach Player 2's camera.** Zooms and other camera changes of
Player 1's (and his camera's motion between ticks at high frame rates) showed in Player 2's half.
- Wanted: P2's half keeps its own field of view and moves only with his own camera.
- Tests: fovzero (control) and fovown.

**BUG-9: Player 1 falling into a death pit reloads the level while Player 2 is up.** Orxon's
pits put the hero into a death descent the game handles itself, remaking the level.
- Wanted: as any other death of P1's while P2 is up (US-34): out 5 s, back beside P2.
- Tests: descent, descentalone (the control: with P2 down it stays the game's death).

**BUG-7 (continued): Gorda City's elevator ignores Player 2.** Reported on Oltanis.
- Found: the elevator (class 685) starts when the hero stands on it (his ground moby, hero +0x2FC,
  is it and +0x30C is 0), near its middle, with his up along its own. The stand-in gave it P2's
  position only, so it saw Player 1's ground: never P2 on it. Other things he stands on read
  more of the hero: a step-on switch (class 1416) +0x30E, a shuttle (557) +0x964 and his mode.
- Fix: for the update of the moby Player 2 stands on, the hero is his whole (his copy swapped
  in, Player 1's back right after, also when an update's end never comes); for the other mobys
  near him his ground moby and those two words. A lift Player 1 rides and P2 doesn't stays P1's.
- In a test's new game the elevator lies upside down (its placement turns it over) and starts
  for neither player; the tests turn it upright (debug_lift_flip).
- Tests: p2lift (control: no stand-ins, it never starts), p2switch, p2platform, p2elevator.

**BUG-10: the game crashes after Player 2 takes the Hologuise off.** The Hologuise swaps the
hero's moby for its disguise and, at its end, makes the moby it kept (+0xA88) the hero's again:
in P2's copy that was Player 1's moby, so both players' updates drove one moby.
- Wanted: P2 puts the disguise on and off as P1 does; P1's disguise doesn't send P2 away.
- Tests: holo, holop1.

**US-38: The sections Player 2 sits out are tested.** As the players, we want the parts of the
game that stay single-player (Clank, Giant Clank, the hoverboard races, the ship) checked with
the mod on, so that a session with two players never breaks there.
- With P2 joined before: P2 waits (full screen, the game's own), the section plays as without
  the mod, no crash, and P2 joins again when Ratchet is back on foot, where a test can get there.
- Tests by script: Clank (Orxon's start), Giant Clank, a hoverboard race (Rilgar or Kalebo III),
  the ship's flying sections.
- Found by the tests: in the ship's flying sections and the hoverboard races the hero's moby is
  still Ratchet's (class 0), so Player 2 stayed in and was dragged off and lost. He now waits there
  too: the mod reads the hero's form (+0x20A4) and state as the port's touch controls do.

## Stage 9 (asked for by the user, 2026-12-15)

**BUG-11: L1 does nothing for Player 2.** RAC1's L1 is the first-person view: the hero's look
state, and the camera system switches to its first-person camera (camera id 4, the "hero-aligned"
camera). Player 2's camera was the mod's own copy of the follow camera, which has no first person.
- Wanted: P2 holding L1 sees in first person in his half, turns it with his right stick, and his
  shots go where he looks, as P1's do.
- Found on the way (with US-39): the first-person camera starts only after the hero has asked for
  it for 7 ticks, counted in the level's camera table (the camera's info, +0x20), outside the
  camera block: each player's camera update started the other's count again, so L1 gave first
  person only while both held it. Each player has his own count now. And the game's reticle in
  first person is in the middle of its 2D picture, which the split draws over the whole window:
  it was on the line between the halves. It is drawn in the middle of the half of the player who
  looks in first person now (and for a few ticks after, as the game fades it).
- Test: p2fps (P2 holds L1 alone: his camera is the game's camera 4, his eye 1.59 from him, the
  reticle shows, P1's camera stays behind him; then P1 alone, the same the other way; never
  both).
- Status: done.

**US-39: Player 2's camera is the game's own.** As player 2, I want my camera to behave exactly
like player 1's: the same turn and tilt, follow, walls, the level's fixed cameras in their rooms,
first person on L1, swimming, lifts and the gadgets' cameras.
- How: after the level's update, the mod runs the game's camera update (Camera_UpdateFrame) again
  for P2, with his hero, his pad and his own copy of the camera's memory in place, and puts P1's
  back. His copy is the camera block, the 48 camera slots, the backup camera, the cameras' state
  buffers, the follow and first-person cameras' few globals (what the camera update writes,
  measured with debug_camset, Novalis) and the first-person cameras' counts (BUG-11). The fade the
  update takes its rate off and the stamp its collision tests leave in the mobys are put back.
  P2's hero update also sees his camera, so his walking direction and his aim follow his view.
  Each time he joins or comes back (a fall, a respawn, a new level) his copy is made again from
  P1's and his camera is put behind him (init_camera_system).
- His half shows the view his camera made (its eye and rows), at the game's own field of view.
- The camera block's view matrices (+0x40, four of them) are built when the game draws, not in
  the camera update, so his copy would keep the ones of his join: they are made for him from his
  rows and the fixed projection part of P1's, after each of his camera updates.
- Found with it: the Tesla Claw scenario (w19) put P2 2 m from a peckbot at a ledge; he drops off
  it and the peckbot ends up beside him, out of the Claw's reach. P1 put there does no better. It
  passed before only because P2 aimed along a camera that wasn't his. It runs from 4 m now.
- The mod's own follow camera stays behind debug_perf 65536, and is used if a build lacks the
  camera functions.
- Tests: p2cam (his right stick turns his camera, P1's stays), p2fps, p1cam, the old tests.
- Status: done.

**BUG-5 (again): Player 1 turning his camera still moves Player 2's half.** The latch is held
(stage 6), but P2's half still moved while P1 turned.
- Found: P2's half is placed relative to the camera the port draws the frame with, which is P1's
  camera blended between the last two ticks. The mod took P1's camera for those ticks after each
  tick (on_frame, from camera_view), which is before the game's next update, the one the port
  draws: always one tick behind. Each frame, P2's half turned by P1's whole turn in a tick.
  Measured in the top overlay: the port's camera was the mod's newest tick plus one more tick's
  turn, every frame.
- Fix: both cameras are taken at the end of the level's update, from the camera blocks, right
  after P2's camera update. And the mod checks its moment between ticks against the port's on the
  frame drawn: the point ahead of P1's camera blended at a guess is in the middle of the picture
  only at the port's own, which the overlay's projection shows. The mod's clock follows that
  measure. The old way stays behind debug_perf 131072.
- Then (2026-12-15, the user: "when P1 moves the camera, P2's moves a bit and is forced back, it
  shudders"): the guess was still wrong on single frames, and wrongest on a busy machine:
  - The port blends a frame only when the tick before its tick was kept too (frame.cpp
    keep_tick's `adjacent`). A frame that comes after a tick that got no frame shows the newest
    tick unblended. The mod blended those frames anyway, so on each one P2's half jumped by up to
    almost all of P1's move in a tick, then went back on the next frame.
  - Fix: the mod reads the port's own alpha for the frame (the executable's symbol
    `openrac::frontend::pacing`, Pacing::last_alpha, set just before the views begin; checked by
    the symbol's size, src/port_pacing.h). It does not blend a frame whose tick came after one
    with no frame begun. And it uses the port's own cut test (8 units off the eye's pace, forward
    cosine under 0.7), not its own (3 units, 0.85).
  - The clock guess stays as the fallback when the symbol isn't there (another OpenRAC version),
    and debug_perf 131072 still turns both off.
- Result (Xephyr, 55 to 140 frames a second, vsync on and off, two games at once): the mod's
  moment is the port's on every frame measured: off by 0.000 on average, at most 0.001 of a
  tick. It was 0.1 on average and up to 0.9 on single frames.
- Tests can run with other settings: SPLIT_INI="vsync=off,frame_rate=240" (tests/run_driver.py).
- Test: p1turn (P1 turns at full speed and back while P2 stands still: the mod's moment against
  the port's, 120 frames at a time).
- Status: done; to try with real pads at the user's frame rate.

**US-40: everything Player 2 can do is tested.** As the players, we want a test run that has
Player 2 do everything a player can do in RAC1, so that a session never finds a part that
breaks for him.
- Moves: walk, run, jump, double jump, high jump (crouch jump), long jump, side flip, crouch,
  strafe (L2/R2), wrench swing, wrench throw, swim and dive, ladders, ledges, rails (Grindboots).
- Camera: turn and tilt, first person (L1), the level's fixed cameras.
- Gadgets: Heli-Pack, Thruster-Pack, Hydro-Pack, Swingshot, Magneboots, Grindboots, O2 Mask,
  Hologuise, Trespasser, Metal Detector, Taunter (the Hydrodisplacer stays P1's: out of scope).
- Test tool: the pad fixture plays controller 1 too (its setting script1), so a scenario can have
  both players do exactly the same.
- Weapons: every weapon that can be bought (the Visibomb is refused, US-19).
- Pickups and the world: bolts, crates of each kind, nanotech, ammo, gold bolts, the vendor,
  doors, lifts, switches, enemies that hurt him, death and coming back, falling out.
- Each item is a scenario in tests/run_scenarios.py (an old one where one exists); a table in
  this file says which one covers it, and lists what a script cannot reach for a person to try.

| What P2 does | Scenario | |
|---|---|---|
| Walk, run, jump, double jump, crouch, high jump, long jump, side flips (L2/R2), wrench combo, wrench slam, comet strike | p2moves | his move states, the standing ones against P1's doing the same |
| Turn and tilt the camera | p2cam | |
| First person (L1), its reticle | p2fps | |
| First person (L1) and fire: shots where he looks | p2aim | BUG-14 |
| The Trespasser's lock: his puzzle, its rings, Triangle out | p2trespasser, p1trespasser | BUG-13 |
| The camera unmoved by P1's turning | p1cam, p1turn | |
| Wrench at crates and enemies | crate, peckbot | |
| Blaster, Bomb Glove, Devastator, Pyrocitor, Mine Glove, Walloper, Tesla Claw, Glove of Doom, R.Y.N.O. | blaster, blastenemy, wheel, walloper, weapons (w10 to w23) | |
| Suck Cannon, Morph-o-Ray, Drone Device, Decoy Glove, Taunter | w9, w21, w24, w25, w14 | fired at a peckbot: no crash, its effect |
| Visibomb (refused) | visibomb | |
| His own weapon wheel, double Triangle | wheel, bothswitch, diffmine, p2double | |
| Thruster-Pack glide | p2flames, p2menu | |
| Swingshot | swing, swingjoin | |
| Magneboots | magnet | |
| Hologuise | holo, holop1 | |
| Bolts, crates, nanotech, ammo, gold bolts, upgrades | crate, nanotech, ammocrate, gold, upgrade | |
| His ammo panel, also while P1 holds no weapon | p2ammo, p2ammowrench | BUG-12 |
| Doors, lifts, switches, platforms | p2door, p2elevator, p2lift, p2switch, p2platform | |
| Enemies hurt him, death, coming back, falling out | blastenemy, p2death, fall, bothdown, bothdown2 | |
| Pause menu, vendor, ship, his own menu | pause, vendor, ship, p2menu, menu, keep | |
| Clank, Giant Clank, the ship, the hoverboard race (P2 waits) | clank, giant, jet, hover | |

For a person to try (no script reaches them yet: they need a place in a level the tests don't
load, or a part of the story the new game hasn't reached): swimming and diving with the O2 Mask
and the Hydro-Pack, ladders, ledges and shimmying, Grindboots rails, the Heli-Pack,
the Metal Detector, cranks (Bolt Grabber), the Persuader.

**BUG-12: Player 2's ammo shows only while Player 1 holds a weapon** (user, 2026-12-15: "when p1
has no weapon the ammo is not showing for p2").
- Cause: Player 2's panel was a copy of Player 1's HUD slot. With the Wrench in Player 1's hand
  that slot is empty, so there was nothing to copy.
- Fix: Player 2's panel is the game's own, made by its own call (queue_animation_update,
  func_001FFB38) in a free HUD slot with his weapon's icon, ammo and most. It is put where
  Player 1's would be and moved into his half. It closes the game's way (func_001FFDA0) when
  his item has no ammo.
- Tests: p2ammo, p2ammowrench (Player 1 holds the Wrench: Player 2's Blaster shows 100 of 200
  in his half).
- Status: done.

**BUG-13: Player 2 can't use the Trespasser** (user, 2026-12-15: "also p2 the trespassor is not
working"; standing on the lock and pressing fire did nothing).
- Cause: the held Trespasser reads the game's one controller, and so did the lock pad, which got
  only a stand-in for Player 2. The pad then asks for the camera of id 5 at the lock, and the port
  leaves out a camera script asked under a stand-in.
- Fix: Player 2's own pad is used while his items update. The lock pad he stands on, or whose
  puzzle he is in, updates with his whole state (hero, pad, camera) instead of a stand-in, so
  his camera goes to the lock and his D-pad turns and picks the rings. Down is the game's in the
  puzzle, not the hold-to-recall. The puzzle's rings are drawn in the half of the player who is
  in it, for Player 1 too (before, Player 1's covered both halves).
- Tests: p2trespasser (Eudora's lock: his puzzle starts, camera 5 is his and not Player 1's, the
  rings turn and change, Triangle leaves), p1trespasser (Player 1's puzzle in his half).
- Status: done; finishing a whole lock was not scripted (the right turns differ per lock).

**BUG-14: Player 2's shots in first person miss where he aims** (user, 2026-12-15: "with l1 and
shooting, the missiles dont go to the aimed place").
- Cause: in first person the Blaster aims along the camera's rotation matrix (the first matrix of
  the camera block, built when a frame is drawn). The mod gave Player 2 his camera's view but not
  that matrix, so his shots went along Player 1's view.
- Fix: that matrix is swapped with the rest of his camera (all five of the block's matrices).
- Test: p2aim (Player 2 turns in first person and fires: each bolt flies along his camera, off by
  0.0x; before, off by 0.75).
- Status: done.

## Out of scope for the first version (can become later stories)

- Online play (the existing Multiplayer mod covers that), and 3–4 players.
- P2 using the Hydrodisplacer and Hoverboard races (the traversal gadgets are US-28).
- Clank-only sections, Giant Clank, space combat and turret sections: these stay single-player
  (US-40 checks that P2 waits there, not that he plays them)
  full screen while P2 waits.
- P2 collecting story items: only P1 progresses the story (gold bolts and skill points: US-29).
- Keyboard + mouse for Player 2.
- Platforms other than Linux at first. CI builds Windows/macOS too, but they are only tested here
  on Linux.

## Definition of done (every story)

- `check_mod.py` clean, builds, smoke test loads.
- A `play_test.py` script that shows the story working (scripted pad-2 input, `expect` checks,
  screenshots).
- Anything a script can't check, such as how it feels to play with two real controllers, is
  listed for a person to test.
