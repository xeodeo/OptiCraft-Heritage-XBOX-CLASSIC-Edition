#!/usr/bin/env python3
"""Post-link packaging for PS2 builds (port of the POST_BUILD steps in cmake/ps2.cmake).

The -s link flag drops the symbol table but leaves non-loaded MIPS debug sections
(.pdr, .mdebug, .comment) in the file (~400 KB). Validate the linked layout,
strip those sections, validate the exact deployable file, and only then replace
the staged USB ELF -- a failed link or validator therefore cannot publish a
stale or malformed binary. The IOP modules the runtime loads from data/irx are
staged alongside.
"""
import argparse
import os
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ps2_validate_elf import run as validate_elf  # noqa: E402


def stage(src, dest):
    os.makedirs(os.path.dirname(dest), exist_ok=True)
    if not os.path.exists(src):
        sys.exit("PS2 build: missing module to package: " + src)
    if not os.path.exists(dest) or os.path.getmtime(dest) < os.path.getmtime(src):
        shutil.copy2(src, dest)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--readelf", required=True)
    ap.add_argument("--objcopy", default="")
    ap.add_argument("--elf", required=True)
    ap.add_argument("--linked-report", required=True)
    ap.add_argument("--packaged-report", required=True)
    ap.add_argument("--strip", action="store_true")
    ap.add_argument("--outdir", required=True, help="bin/<ps2_output_dir>")
    ap.add_argument("--appdir", required=True, help="USB staging root (…/usb/MCBETA)")
    ap.add_argument("--irxdir", required=True, help="PS2SDK iop/irx directory")
    ap.add_argument("--stage-irx", action="append", default=[],
                    help="module name to copy into data/irx (repeatable)")
    ap.add_argument("--stamp", default="")
    args = ap.parse_args()

    if args.strip:
        if not args.objcopy:
            sys.exit("PS2 build: objcopy is required to strip and package a Release ELF")
        validate_elf(args.readelf, args.elf, args.linked_report, "linked")
        subprocess.run([args.objcopy, "--strip-all", "-R", ".pdr", "-R", ".mdebug",
                        "-R", ".comment", args.elf], check=True)
        validate_elf(args.readelf, args.elf, args.packaged_report, "packaged")
    else:
        validate_elf(args.readelf, args.elf, args.packaged_report, "packaged-unstripped")

    os.makedirs(args.appdir, exist_ok=True)
    os.makedirs(args.outdir, exist_ok=True)
    shutil.copy2(args.elf, os.path.join(args.outdir, "OptiCraft.elf"))
    shutil.copy2(args.elf, os.path.join(args.appdir, "OptiCraft.elf"))

    for name in args.stage_irx:
        stage(os.path.join(args.irxdir, name + ".irx"),
              os.path.join(args.appdir, "data", "irx", name + ".irx"))
    if args.stamp:
        with open(args.stamp, "w") as fh:
            fh.write("ok\n")


if __name__ == "__main__":
    main()
