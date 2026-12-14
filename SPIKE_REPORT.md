# US-0 spike report: Option A works

Date: 2026-12-13. OpenRAC 1.2.0, interface 1.42, SDK 1.42.3, Ratchet & Clank PAL. Tested only with
the test driver (scripted pad 1, built-in demo pattern on pad 2), not with two real controllers.

## Result

**Player 2 runs on the game's own hero code.** Each tick, after P1's hero update, the mod swaps
P2's state into the game, runs `Hero_Update` a second time and swaps P1's state back.

| Acceptance criterion (US-0) | Result |
|---|---|
| A second Ratchet runs, jumps and swings the wrench from pad 2 | yes: states 2 (run), 7 (jump), 19 (wrench) logged, seen in screenshots |
| P1 unaffected | P1 walks, jumps, swings, runs downhill on pad 1 while P2 plays. **One leak:** P2's update writes P1's moby `+0x9C` on about 1 tick in 30 (to fix) |
| No crash or corruption over 5 min, a death and a level reload | yes: more than 5 min in total across Novalis and Aridia, with P1's death (level rebuilt, P2 rejoins) and a flight to Aridia (P2 rejoins there) |
| A second view shown as half of the screen | yes: the port draws a second view and the mod puts it on the right half |

## What has to be swapped (PAL)

| State | Where | How found |
|---|---|---|
| Hero struct | `0x13F450`, `0x23B0` bytes (position `+0x80`, moby `+0x2080`, state `+0x2084`) | the port's stand-in guard, then a write-set probe |
| Hero aux block (manipulator records `0xB0` apart, linked into the moby's list at `+0x64`) | level-0 address `0x17A780`, `0xD10` bytes, **relocated per level** (`relocate_level(0, …)`) | the hang's backtrace, then the write-set probe |
| Pad struct of controller 1 | `0x13CA40`, `0x350` bytes; port at `+0x194` | memory diff; `func_00217F68(pad)` is the game's pad update |
| Per-tick globals the renderer reads for his pose | `0x15F520`, `0x174340`, `0x184720`, `0x197580` (small) | write-set probe. **Assumed the same in every level**: true in Novalis and Aridia, unchecked elsewhere |
| P2's body | a figure (`figure_create`) used as his moby; its chain head at `+0x64` copied from P1's | — |
| P2's held items (Clank, wrench, weapon) | P2's copy of hero `+0x1090`, `+0x1180..+0x118C` cleared at join, so the game spawns his own | write-set probe (those mobys change every tick) |

P2's pad: the mod copies P2's pad struct in, sets the port to 1 and calls the game's pad update, so
controller 2 goes through the game's own input code.

Not swapped, on purpose: five globals that point at P1's moby (`0x160058` …). Pointing
`0x160058` at P2's moby crashes in collision, and P2 works without changing the others.

## What doesn't work yet (MVP work, in the stories)

- **P2's camera** is P1's camera moved to P2 (same direction). When P2 is near a wall, his half is
  inside rock or plants, or black. He needs his own follow camera (US-4).
- **The left half** is P1's full picture cropped, not a half-width view of his own (US-4, US-5).
- **P2's half is read back through the CPU** (one frame late, costs time). The MVP should draw the
  view's texture straight onto the window (US-8).
- **The `+0x9C` leak** into P1's moby.
- **Other levels:** the four per-tick globals are assumed, not checked. Only Novalis and Aridia
  were tested.
- **Not tested yet:** P2's death, P2 taking hits, P2 shooting, enemies noticing P2, NTSC.

## Tools made on the way

- `debug_probe`: memory snapshots while the driver presses buttons (found the pad struct).
- `debug_writeset`: which bytes `Hero_Update` writes, over hundreds of ticks (found the blocks above).
- `debug_stage`, `debug_refs`: switches for isolating parts of the swap.
- `.claude/hooks/check_freeze.py`: a Claude Code hook that runs after every `play_test.py` or
  `smoke_test.py` run (and after failed ones). It reports a hung game, with its last log lines and
  a gdb command, or a crash with its report, and kills a hung test game. It caught a crash that
  `play_test.py` had reported as PASS.
