#!/usr/bin/env python3
"""Copy a freshly linked executable into bin/<Config> and make it runnable.

Port of the POST_BUILD copy/chmod step in CMakeLists.txt.
"""
import os
import shutil
import sys


def main():
    src, dest_dir, stamp = sys.argv[1], sys.argv[2], sys.argv[3]
    os.makedirs(dest_dir, exist_ok=True)
    dest = os.path.join(dest_dir, os.path.basename(src))
    shutil.copy2(src, dest)
    if os.name != "nt":
        os.chmod(dest, os.stat(dest).st_mode | 0o111)
    with open(stamp, "w") as fh:
        fh.write(dest + "\n")


if __name__ == "__main__":
    main()
