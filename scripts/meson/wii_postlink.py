#!/usr/bin/env python3
"""Post-link packaging for Wii builds (port of cmake/wii.cmake post-build steps)."""
import argparse
import os
import shutil
import subprocess
import sys

from wii_check_no_tls import main as _tls_main  # noqa: F401


def check_no_tls(readelf, elf):
    if not readelf or not os.path.exists(readelf):
        print("Wii build: readelf not found; skipping thread-local-storage check")
        return
    r = subprocess.run([sys.executable, os.path.join(os.path.dirname(__file__), 'wii_check_no_tls.py'),
                        readelf, elf])
    if r.returncode != 0:
        sys.exit(r.returncode)


def write_meta(app_dir, version):
    os.makedirs(app_dir, exist_ok=True)
    meta = os.path.join(app_dir, 'meta.xml')
    with open(meta, 'w', encoding='utf-8') as fh:
        fh.write("""<?xml version="1.0" encoding="UTF-8"?>
<app version="1">
    <name>OptiCraft</name>
    <coder>OptiJuegos</coder>
    <version>%s</version>
    <short_description>Minecraft Beta 1.7.3 C++ port</short_description>
    <long_description>Minecraft Beta 1.7.3 ported to C++ and to the Nintendo Wii.
Install to apps/OptiCraft/ on an SD card or a USB drive; both work.
Game data is read from that folder's data/ and worlds are saved there.</long_description>
    <no_ios_reload/>
</app>
""" % version)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--elf', required=True)
    ap.add_argument('--outdir', required=True)
    ap.add_argument('--appdir', required=True)
    ap.add_argument('--version', required=True)
    ap.add_argument('--readelf', default='')
    ap.add_argument('--elf2dol', default='')
    ap.add_argument('--stamp', required=True)
    args = ap.parse_args()

    os.makedirs(args.outdir, exist_ok=True)
    shutil.copy2(args.elf, os.path.join(args.outdir, os.path.basename(args.elf)))
    check_no_tls(args.readelf, args.elf)
    write_meta(args.appdir, args.version)
    if args.elf2dol and os.path.exists(args.elf2dol):
        dol = os.path.join(args.appdir, 'boot.dol')
        subprocess.check_call([args.elf2dol, args.elf, dol])
        print('elf2dol: ' + dol)
    else:
        print('Wii build: elf2dol not found; no boot.dol produced (Dolphin can still load the .elf)')
    with open(args.stamp, 'w') as fh:
        fh.write('ok\n')


if __name__ == '__main__':
    main()
