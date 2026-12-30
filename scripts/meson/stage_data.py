#!/usr/bin/env python3
"""Replace a staged data directory with a fresh copy of the source tree.

Port of the file(COPY ...) staging steps in cmake/ps2.cmake, cmake/wii.cmake
and cmake/xbox.cmake (file(COPY) merges; the destination is removed first so a
deleted source file does not linger in the staged copy).
"""
import os
import shutil
import sys


def main():
    src, dest = sys.argv[1], sys.argv[2]
    stamp = sys.argv[3] if len(sys.argv) > 3 else None
    if not os.path.isdir(src):
        sys.exit("stage_data: no such source directory: " + src)
    if os.path.isdir(dest):
        shutil.rmtree(dest)
    elif os.path.exists(dest):
        os.remove(dest)
    shutil.copytree(src, dest)
    if stamp:
        with open(stamp, "w") as fh:
            fh.write(dest + "\n")


if __name__ == "__main__":
    main()
