"""Run play_test.py without requesting unused multi-argument passthroughs.

The driver's comma-separated list splits signatures like i32(i32,i32).
Filter its automatic passthrough discovery only. It still copies the original
mod package and manifest to the scratch session, including every real hook.
"""
import os
import runpy
import sys

driver = sys.argv.pop(1)
main = runpy.run_path(driver)["main"]
load_manifest = main.__globals__["load_manifest"]


def test_manifest(path):
    manifest = load_manifest(path)
    if manifest["id"] == "rac1-splitscreen":
        manifest = dict(manifest, hooks=[h for h in manifest["hooks"] if h not in ("rac1.weapon.take_ammo", "rac1.item.give")])
    return manifest


main.__globals__["load_manifest"] = test_manifest

# SPLIT_INI="key=value,...": settings over the copy of the player's (e.g. a 120 frame cap without
# vsync, for frames between the game's ticks as on a fast screen).
overrides = dict(kv.split("=", 1) for kv in os.environ.get("SPLIT_INI", "").split(",") if "=" in kv)
if overrides and "scratch_settings" in main.__globals__:
    scratch_settings = main.__globals__["scratch_settings"]

    def test_settings(*args, **kwargs):
        out = scratch_settings(*args, **kwargs)
        lines = [l for l in out.read_text().splitlines() if l.split("=", 1)[0].strip() not in overrides]
        out.write_text("\n".join(lines + [f"{k} = {v}" for k, v in overrides.items()]) + "\n")
        return out

    main.__globals__["scratch_settings"] = test_settings
sys.exit(main())
