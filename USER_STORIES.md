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
| US-26 | done | rope scenario: P1 walking off stretches it to 6.8 m on a 6 m rope and drags P2, it settles at 6.00; P2 running out leans 2 m past and pulls P1, drawn back in 1.5 s. Host simulation: no bounce. Measured across the ground (falls don't drag). Person: which stiffness feels right |
| US-28 | partly | Swingshot works: swing scenario (P2 fires at a Kerwan versatarget, states 44 then 45, carried 10 m). Fixed on the way: P2 shared P1's arm-pose manipulator (copied at the join), and a join while P1 jumped crashed the game in P2's first update; now P2 has his own (kept between his leaves, as the level's pool is small) and joins when P1 stands or walks (swingjoin scenario). Grindboots: a jump at a Rilgar class-679 moby was not a rail; untested. Magneboots untested. Person: grind and magnetic walls |
| US-31 | replaced | by US-32: the wheel is the game's own, icons and all |
| US-32 | done | wheel scenario: controller 2's Triangle opens the game's own wheel (the mod adds Triangle to controller 1's report and swaps P2's hero, pad and aux into its update and his hero into its draw); it shows in P2's half at his HUD's scale, with the icons, the item name and ammo; P2 picks the Bomb Glove, P1 keeps the Blaster. Person: how it feels on a real second pad |
| US-33 | done | p1wheel scenario: P1's wheel opens in his half, the split stays; after the pause menu the split is back at once (pause, p1wheel, p2menu). Person: if the split still goes after unpausing, say when |
| US-29 | done | scenarios nanotech (P2 healed 2 -> 3), ammocrate (his bolts; ammo into the shared count), gold (gold bolt taken 76 m from P1), upgrade (P1's maximum 4 -> 5: P2 3 -> 4 at once). A real vendor purchase untested (Orxon) |
| US-30 | done | keep scenario: Bomb Glove and Thruster-Pack picked, ship to Aridia, he arrives with both and his health. Cleared at the title (a loaded file starts him as P1's copy) |
| US-27 | done | wheel, p2menu and visibomb scenarios: P2 picks the Bomb Glove on his wheel and throws it while P1 keeps the Blaster; P2 opens the pause menu with Start and equips the Thruster-Pack, P1 keeps his. Person: how the drawn wheel looks and feels |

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

## Out of scope for the first version (can become later stories)

- Online play (the existing Multiplayer mod covers that), and 3–4 players.
- P2 using the Hydrodisplacer and Hoverboard races (the traversal gadgets are US-28).
- Clank-only sections, Giant Clank, space combat and turret sections: these stay single-player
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
