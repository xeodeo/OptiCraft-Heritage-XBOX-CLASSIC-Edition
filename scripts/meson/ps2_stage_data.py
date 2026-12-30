#!/usr/bin/env python3
"""Stage data/ into the PS2 USB tree (port of the ps2-data target in cmake/ps2.cmake).

data/resources_ps2 is staged as data/resources because that is the name the
asset keys use; data/resources itself (desktop OGG) is never copied -- the PS2
can only play the converted ADPCM. The manifest is generated after the
exclusions below; Ps2ResourceManifest reads it instead of enumerating
data/resources at runtime.
"""
import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ps2_resource_manifest import write_manifest  # noqa: E402


def copytree(src, dest):
    if not os.path.isdir(src):
        sys.exit("ps2-data: no such source directory: " + src)
    if os.path.isdir(dest):
        shutil.rmtree(dest)
    shutil.copytree(src, dest)


def main():
    if len(sys.argv) < 3:
        sys.exit("usage: ps2_stage_data.py <repo-root> <app-dir>")
    root, app = sys.argv[1], sys.argv[2]

    copytree(os.path.join(root, "data", "assets"), os.path.join(app, "data", "assets"))
    copytree(os.path.join(root, "data", "startup"), os.path.join(app, "data", "startup"))
    resources = os.path.join(app, "data", "resources")
    copytree(os.path.join(root, "data", "resources_ps2"), resources)

    # Keep rain/thunder now that PS2 precipitation is enabled. Removing all of
    # ambient silently removed their sound-pool entries from assets.pak. Cave
    # ambience and the much larger legacy loops remain excluded: audsrv's SPU2
    # sample cache has no eviction, so those can exhaust its 2 MB budget.
    for excluded in ("newsound/ambient/cave", "sound/loops"):
        path = os.path.join(resources, excluded)
        if os.path.isdir(path):
            shutil.rmtree(path)

    write_manifest(resources, os.path.join(app, "data", "resources.manifest"))


if __name__ == "__main__":
    main()
