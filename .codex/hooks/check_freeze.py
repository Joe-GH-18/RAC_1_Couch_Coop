#!/usr/bin/env python3
"""Freeze check for OpenRAC test runs (play_test.py / smoke_test.py).

As a Claude Code PostToolUse hook (Bash): reads the hook's JSON on stdin and, for a command that
ran play_test.py or smoke_test.py, checks whether the game froze:

  - the test's output says it stopped the game by its timeout, or the hero was never in control;
  - the run's game.log stopped growing long before the end (the game hung, not just slow);
  - a game process of that run is still alive (a hang play_test did not end): it is killed, as
    only the test's own scratch game is (its --plugins is the run's folder, never the player's).

It answers with additionalContext for Claude, and a one-line systemMessage for the user when it
finds a freeze. By hand: check_freeze.py --run <run folder> [--alive-only].
"""
from __future__ import annotations

import json
import os
import re
import signal
import subprocess
import sys
import time
from pathlib import Path

STALL_S = 25          # a log quiet this long before the end counts as a hang
TEST_RE = re.compile(r"python3?\s+(-\S+\s+)*\S*(play_test|smoke_test)\.py(?!\s+(-h|--help))")


def run_dir_from(command: str, output: str) -> Path | None:
    m = re.search(r"--out[ =](\S+)", command)
    if m:
        return Path(m.group(1).strip("'\""))
    m = re.search(r"files in (\S+)", output)
    if m:
        return Path(m.group(1))
    m = re.search(r"--plugins (\S+)/plugins/plugins\.json", output)
    return Path(m.group(1)) if m else None


def game_processes(run: Path | None) -> list[tuple[int, str]]:
    """The test games still alive: those whose --plugins is in a scratch run folder."""
    out = subprocess.run(["pgrep", "-af", "openrac-rac1|openrac-rac2|openrac-rac3"],
                         capture_output=True, text=True).stdout
    found = []
    for line in out.splitlines():
        pid_s, _, cmd = line.partition(" ")
        if "--plugins" not in cmd or "check_freeze" in cmd:
            continue
        if run is not None and str(run) not in cmd:
            continue
        if run is None and "/play-test/" not in cmd and "/scratchpad/" not in cmd:
            continue
        found.append((int(pid_s), cmd))
    return found


def cpu_state(pid: int) -> str:
    try:
        stat = Path(f"/proc/{pid}/stat").read_text().split()
        ticks = int(stat[13]) + int(stat[14])
        return f"state {stat[2]}, cpu {ticks / os.sysconf('SC_CLK_TCK'):.0f} s"
    except OSError:
        return "gone"


def session_log(cmd: str) -> Path | None:
    """The game's own session log (play_test's game.log is only written out at the end)."""
    m = re.search(r"/(openrac-rac\d-\w+) --data (\S+)", cmd)
    return Path(m.group(2)) / f"{m.group(1)}.log" if m else None


def last_lines(log: Path, n: int = 6) -> list[str]:
    try:
        lines = log.read_text(errors="replace").splitlines()
    except OSError:
        return []
    keep = [l for l in lines if not l.startswith("[info]   for ")]
    return keep[-n:]


def check(command: str, output: str, run: Path | None, alive_only: bool = False) -> tuple[bool, list[str]]:
    notes: list[str] = []
    froze = False
    crash = re.search(r"Crash report: (\S+)", output) or (
        run and (run / "game.log").exists() and re.search(r"Crash report: (\S+)", (run / "game.log").read_text(errors="replace")))
    if crash:
        report = Path(os.path.expanduser(crash.group(1)))
        notes.append(f"the game CRASHED (not a freeze): {report}")
        try:
            head = [l for l in report.read_text(errors="replace").splitlines()[:6] if l.startswith(("Reason", "Game"))]
            notes.extend("  " + l for l in head)
        except OSError:
            pass
        return True, notes
    if not alive_only:
        if re.search(r"note: stopped after \d+ s", output):
            notes.append("the test stopped the game by its timeout")
            froze = True
        if "hero was never in control" in output:
            notes.append("the hero was never in control (the script never ran)")
            froze = True
    log = run / "game.log" if run else None
    if log and log.exists():
        quiet = time.time() - log.stat().st_mtime
        if froze or alive_only:
            notes.append(f"game.log last written {quiet:.0f} s ago")
            if quiet >= STALL_S:
                notes.append("the log went quiet long before the end: the game HUNG (not just slow)")
        tail = last_lines(log)
        if tail and (froze or alive_only):
            notes.append("last log lines:\n    " + "\n    ".join(tail))
    alive = game_processes(run)
    quiet = time.time() - log.stat().st_mtime if log and log.exists() else 0.0
    for pid, cmd in alive:
        live = session_log(cmd)
        if live and live.exists():
            quiet = time.time() - live.stat().st_mtime
            notes.append(f"the game's session log {live} last written {quiet:.0f} s ago")
            if quiet >= STALL_S:
                notes.append("its log went quiet: the game HUNG")
                tail = last_lines(live)
                if tail:
                    notes.append("its last lines:\n    " + "\n    ".join(tail))
        notes.append(f"game process {pid} still alive ({cpu_state(pid)})")
        # After the test, any game left is a hang; while it runs, only one whose log went quiet.
        froze = froze or not alive_only or quiet >= STALL_S
    if froze and alive and not alive_only:
        for pid, _ in alive:
            try:
                os.kill(pid, signal.SIGKILL)
                notes.append(f"killed hung test game {pid}")
            except OSError as e:
                notes.append(f"could not kill {pid}: {e}")
    if froze and run:
        notes.append(
            "to see where it hangs, rerun the same game under gdb: "
            f"cd {run} && timeout -s INT 75 gdb -q -batch -ex run -ex 'thread apply 1 bt 30' --args "
            "<the 'running:' command line of the test>"
        )
    return froze, notes


def main() -> int:
    if len(sys.argv) > 1:
        run = Path(sys.argv[sys.argv.index("--run") + 1]) if "--run" in sys.argv else None
        froze, notes = check("", "", run, alive_only="--alive-only" in sys.argv)
        print(("FROZE" if froze else "ok") + "\n" + "\n".join(notes))
        return 0
    try:
        data = json.load(sys.stdin)
    except ValueError:
        return 0
    command = (data.get("tool_input") or {}).get("command", "")
    if not TEST_RE.search(command):
        return 0
    resp = data.get("tool_response") or {}
    output = ""
    if isinstance(resp, dict):
        output = (resp.get("stdout") or "") + "\n" + (resp.get("stderr") or "")
        if resp.get("backgroundTaskId") or resp.get("isBackgrounded"):
            run = run_dir_from(command, output)
            msg = ("OpenRAC test went to the background: the freeze check cannot see its end. When it "
                   f"finishes, run: python3 .claude/hooks/check_freeze.py --run {run or '<run folder>'}")
            print(json.dumps({"hookSpecificOutput": {"hookEventName": data.get("hook_event_name", "PostToolUse"),
                                                     "additionalContext": msg}}))
            return 0
    elif isinstance(resp, str):
        output = resp
    run = run_dir_from(command, output)
    froze, notes = check(command, output, run)
    if froze:
        what = "crashed" if any("CRASHED" in n for n in notes) else "froze"
        text = f"FREEZE CHECK: the OpenRAC test game {what}.\n- " + "\n- ".join(notes)
        print(json.dumps({
            "systemMessage": f"Freeze check: the test game {what} (" + (str(run) if run else "?") + ")",
            "hookSpecificOutput": {"hookEventName": data.get("hook_event_name", "PostToolUse"), "additionalContext": text},
        }))
    else:
        print(json.dumps({"hookSpecificOutput": {"hookEventName": data.get("hook_event_name", "PostToolUse"),
                                                 "additionalContext": "Freeze check: the test game ran to its end (no freeze)."}}))
    return 0


if __name__ == "__main__":
    sys.exit(main())
