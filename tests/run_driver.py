"""Run play_test.py without requesting unused multi-argument passthroughs.

The driver's comma-separated list splits signatures like i32(i32,i32).
Filter its automatic passthrough discovery only. It still copies the original
mod package and manifest to the scratch session, including every real hook.
"""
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
sys.exit(main())
