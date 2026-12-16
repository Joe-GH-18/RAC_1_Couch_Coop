# Split-screen gameplay checks · 15 December 2026

[Open bugs and reproduction steps](../../BUGS.md)

OpenRAC PAL on Linux, OpenGL, SDK 1.42.3, local release build based on `a0fd974`. The test driver used scripted pads, scratch settings and temporary saves. These runs used software rendering for parallel sessions, so they do not measure performance.

**91 scripted checks passed** across 70 named scenarios, both session layouts and 19 level starts. One field-of-view run failed to load the controller fixture during a concurrent build. It passed on rerun with the fixture loaded. The C++ logic test passed separately.

**43 additional gameplay runs** included repeated inputs, alternate placements and P1 controls. They exposed three issues outside the existing assertions. See BUG-18 for the crank, BUG-19 for the water and BUG-20 for overlapping notifications.

## What worked in the tested situations

| Area | Observed result |
|---|---|
| Joining and leaving | Both layouts split on join and return to full screen on leave. A separate delayed rejoin confirmed the solo view because the standard session captured its solo screenshot too late. All 55 manual recalls completed. |
| Movement | P2 and P1 entered the expected sequence for running, jumps, crouching, flips, wrench combinations, slam and throw. P2 also jumped from the water onto the bank. |
| Camera and HUD | Independent turning, tilt input, first-person entry and exit, reticle, aim direction, field of view, health and ammo checks passed. |
| Menus | Both players could open their menus. Switching layout and changing P2 to green took effect after resuming. P2 bought the Pyrocitor at the Novalis vendor. The balance fell from 50,000 to 47,500 bolts. |
| Inventory and combat | Both wheels, quick switching, enemy hits and crate breaks passed their scripted checks. The same firing sequence left both counters at 100/200 in free mode and 81/200 in shared mode. The game blocked P2’s Visibomb as designed. |
| Pickups | Bolts, ammo, nanotech healing, a gold bolt and a maximum health upgrade passed. |
| Gadgets | Heli-Pack glide and high jump, Thruster-Pack glide, Swingshot, magnetic footing, Hologuise and both players’ Trespasser entry, controls and exit worked in the tested scenes. |
| Water | P2 swam, dived briefly, resurfaced and jumped out. The O2 Mask appeared during a dive and the air meter was absent. The unmasked control showed the meter. See BUG-19 for the visual failure. |
| World objects | The sliding door, elevators, step switch and moving platform reacted to P2. The bolt crank failed separately. |
| Death and travel | Individual deaths, both death orders, falls, checkpoint handling, planet travel and equipment retention passed. BUG-17 remains a forced-fall camera observation. |
| Solo sections | P2 waited for Clank, Giant Clank, the Gemlik ship and the Rilgar hoverboard race. The split returned after Giant Clank reverted. |

## Limits of the checks

- The level runs covered the opening area of each level. P2 moved at least 3 m in 18 levels and correctly waited on Orxon. These were not campaign playthroughs.
- On Kalebo III, P1 and P2 both fell off the same rail segment after brief contact. Sustained grinding remains unverified. The ledge run reached the bank without a hanging or shimmy state. Ladders remain unverified.
- The Metal Detector equipped and followed P2 on Umbris. A buried reward was not confirmed. Hydro-Pack input produced a burst, but sustained underwater travel, oxygen depletion and drowning remain unverified.
- Full Trespasser puzzle completion, the Persuader discount, story progression, complete races and flight sequences, save reloads, real controller assignment and unplugging remain unverified. The Taunter, Drone Device and Decoy Glove checks establish limited behavior, not every effect.
- Rope and distance settings were excluded from evaluation. The existing scenarios use per-run settings to keep the players apart for some tests.

## Repeating the scripted checks

Run from the project root after building, with `SDK` set to the local SDK directory. The explicit scenarios omit the settings tests. The non-rope pause options were exercised separately.

```sh
python3 tests/play_session.py --sdk "$SDK" --layout side_by_side
python3 tests/play_session.py --sdk "$SDK" --layout top_bottom --travel
python3 tests/run_scenarios.py --sdk "$SDK" \
  blaster blastenemy crate peckbot fall pause vendor ship p1death p2death p1pit bothdown \
  fovzero fovown descent descentalone bothdown2 walloper wheel bothswitch diffmine \
  p2double p1double p1cam p2moves p1turn p2cam p2fps p2flames p2ammo p2aim p2trespasser \
  p1trespasser p2ammowrench p2vendor magnet p2door p2lift p2elevator p2switch p2platform \
  p1wheel p2menu keep nanotech ammocrate gold upgrade swing swingjoin visibomb holo \
  holop1 clank giant jet hover recalls weapons more
python3 tests/levels.py --sdk "$SDK"
```
