#!/usr/bin/env python3
"""Build-time replacement for a live PS2 disc directory listing.

Port of cmake/ps2_resource_manifest.cmake -- see the comment there for why
cdrom0: enumeration is broken at runtime and the tree is reconstructed from
this generated file instead.
"""
import os
import sys


def write_manifest(root, output):
    entries = []
    for dirpath, _dirnames, filenames in os.walk(root):
        for name in filenames:
            entries.append(os.path.relpath(os.path.join(dirpath, name), root)
                           .replace(os.sep, "/"))
    entries.sort()

    with open(output, "w") as fh:
        for entry in entries:
            fh.write(entry + "\n")
    print("PS2 build: resource manifest -> %s (%d files)" % (output, len(entries)))


def main():
    if len(sys.argv) < 3:
        sys.exit("usage: ps2_resource_manifest.py <root> <output>")
    write_manifest(sys.argv[1], sys.argv[2])


if __name__ == "__main__":
    main()
