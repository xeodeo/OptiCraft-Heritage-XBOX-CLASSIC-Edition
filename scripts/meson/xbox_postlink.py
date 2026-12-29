#!/usr/bin/env python3
"""Post-link Xbox packaging (port of cmake/xbox.cmake POST_BUILD steps).

Pure Python: no PowerShell. External tools (bundler, imagebld, extract-xiso) are
invoked as commands and may be prefixed with wine on non-Windows hosts.
"""
import argparse
import os
import shutil
import subprocess
import sys

from xbox_patch_pe import patch as patch_pe
from xbox_patch_sse2 import patch as patch_sse2


def run(cmd, cwd=None):
    print('+ ' + ' '.join(cmd))
    subprocess.check_call(cmd, cwd=cwd)


def maybe_run(cmd, cwd=None):
    print('+ ' + ' '.join(cmd))
    return subprocess.call(cmd, cwd=cwd)


def copy_if_different(src, dst):
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    if os.path.exists(dst) and os.path.getsize(dst) == os.path.getsize(src):
        if open(src, 'rb').read() == open(dst, 'rb').read():
            return
    shutil.copy2(src, dst)


def copytree_if_different(src, dst):
    if not os.path.isdir(src):
        return False
    for root, dirs, files in os.walk(src):
        rel = os.path.relpath(root, src)
        out_root = dst if rel == '.' else os.path.join(dst, rel)
        os.makedirs(out_root, exist_ok=True)
        for name in files:
            copy_if_different(os.path.join(root, name), os.path.join(out_root, name))
    return True


def rm_tree(path):
    if os.path.isdir(path):
        shutil.rmtree(path)
    elif os.path.exists(path):
        os.remove(path)


def parse_cmd(s):
    # Commands are passed as a single ';'-joined string from meson (or empty).
    if not s:
        return []
    return [p for p in s.split(';') if p]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--exe', required=True)
    ap.add_argument('--map', required=True)
    ap.add_argument('--src-root', required=True)
    ap.add_argument('--bin-dir', required=True)
    ap.add_argument('--iso-dir', required=True)
    ap.add_argument('--xdk-root', default='')
    ap.add_argument('--data-dir', default='')
    ap.add_argument('--assets-pak', default='')
    ap.add_argument('--bundler', default='')   # ; separated command prefix/path
    ap.add_argument('--imagebld', default='')
    ap.add_argument('--extract-xiso', default='')
    ap.add_argument('--title-name', default='OptiCraft by xeodeo')
    ap.add_argument('--title-id', default='0xFFFF4F47')
    ap.add_argument('--stack-size', default='0x40000')
    ap.add_argument('--limit-memory', action='store_true')
    ap.add_argument('--launcher', action='store_true')
    ap.add_argument('--autopilot', action='store_true')
    ap.add_argument('--async-chunk-io', action='store_true')
    ap.add_argument('--deploy-dir', default='')
    ap.add_argument('--stamp', default='')
    args = ap.parse_args()

    src = args.src_root
    iso_dir = args.iso_dir
    os.makedirs(iso_dir, exist_ok=True)

    # Stage data.
    assets_pak = args.assets_pak if args.assets_pak and os.path.exists(args.assets_pak) else ''
    data_dir = args.data_dir
    if not os.path.isabs(data_dir):
        data_dir = os.path.join(src, data_dir)
    if assets_pak:
        rm_tree(os.path.join(iso_dir, 'data'))
        proto = os.path.join(src, 'resources', 'proto')
        if os.path.isdir(proto):
            copytree_if_different(proto, os.path.join(iso_dir, 'data', 'resources', 'proto'))
    elif os.path.isdir(os.path.join(data_dir, 'assets')):
        copytree_if_different(os.path.join(data_dir, 'assets'), os.path.join(iso_dir, 'data', 'assets'))
        copytree_if_different(os.path.join(data_dir, 'resources'), os.path.join(iso_dir, 'data', 'resources'))
        choc = os.path.join(src, 'scripts', 'chococraft')
        if os.path.isdir(os.path.join(choc, 'assets')):
            copytree_if_different(os.path.join(choc, 'assets'), os.path.join(iso_dir, 'data', 'assets'))
            copytree_if_different(os.path.join(choc, 'resources'), os.path.join(iso_dir, 'data', 'resources'))
        proto = os.path.join(src, 'resources', 'proto')
        if os.path.isdir(proto):
            copytree_if_different(proto, os.path.join(iso_dir, 'data', 'resources', 'proto'))
    else:
        print("Xbox build: no game data at '%s' (expects assets/ and resources/); the ISO will not have data/." % data_dir)

    if assets_pak:
        copy_if_different(assets_pak, os.path.join(iso_dir, 'assets.pak'))

    # PE fixups.
    patch_pe(args.exe)
    patch_sse2(args.exe, args.map)

    # Title/save images via bundler.
    media_dir = os.path.join(src, 'scripts', 'xbox', 'media')
    bundler = parse_cmd(args.bundler)
    title_image = os.path.join(args.bin_dir, 'titleimage.xpr')
    save_image = os.path.join(args.bin_dir, 'saveimage.xpr')
    have_images = False
    if bundler and os.path.exists(os.path.join(media_dir, 'titleimage.rdf')):
        os.makedirs(args.bin_dir, exist_ok=True)
        try:
            run(bundler + ['titleimage.rdf', '-o', title_image, '-q'], cwd=media_dir)
            run(bundler + ['saveimage.rdf', '-o', save_image, '-q'], cwd=media_dir)
            have_images = True
        except Exception as e:
            print('warning: bundler failed (%s); continuing without dashboard images' % e)

    # imagebld -> XBE
    imagebld = parse_cmd(args.imagebld)
    if not imagebld:
        sys.exit('Xbox build: imagebld command not configured (set xbox_imagebld in cross file / XDK path)')
    xbe = os.path.join(iso_dir, 'default.xbe')
    cmd = imagebld + [
        '/NOLOGO',
        '/STACK:' + args.stack_size,
        '/TESTID:' + args.title_id,
        '/TESTREGION:0x80000007',
        '/TESTMEDIATYPES:0x400003FF',
        '/TESTNAME:' + args.title_name,
        '/NOLIBWARN',
    ]
    if have_images:
        cmd += ['/TITLEIMAGE:' + title_image, '/DEFAULTSAVEIMAGE:' + save_image]
    if args.limit_memory:
        cmd += ['/LIMITMEM']
    cmd += ['/IN:' + args.exe, '/MAP:' + args.map, '/OUT:' + xbe]
    run(cmd)

    if not args.launcher:
        game_name = 'OptiCraft_exp' if args.async_chunk_io else 'OptiCraft'
        shutil.copy2(xbe, os.path.join(iso_dir, game_name + '.xbe'))
        shutil.copy2(xbe, os.path.join(iso_dir, game_name + '_720p.xbe'))
        cover = os.path.join(src, 'scripts', 'xbox', 'media', 'cover.png')
        if os.path.exists(cover):
            shutil.copy2(cover, os.path.join(iso_dir, 'default.tbn'))
        if not assets_pak:
            legacy = os.path.join(iso_dir, 'data', 'assets', 'legacy')
            os.makedirs(legacy, exist_ok=True)
            logo = os.path.join(src, 'scripts', 'xbox', 'media', 'logo3.png')
            if os.path.exists(logo):
                copy_if_different(logo, os.path.join(legacy, 'logo3.png'))

    # ISO
    extract_xiso = parse_cmd(args.extract_xiso)
    iso_path = os.path.join(args.bin_dir, 'OptiCraft.iso')
    if extract_xiso and not args.launcher:
        if os.path.exists(iso_path):
            os.remove(iso_path)
        # extract-xiso mangles forward-slash absolute paths on Windows; give native ones.
        iso_dir_arg = os.path.normpath(iso_dir)
        iso_out = os.path.normpath(iso_path)
        run(extract_xiso + ['-c', iso_dir_arg, iso_out])

    # Deploy
    if extract_xiso and args.deploy_dir and not args.autopilot and os.path.exists(iso_path):
        os.makedirs(args.deploy_dir, exist_ok=True)
        copy_if_different(iso_path, os.path.join(args.deploy_dir, 'OptiCraft.iso'))
        print('Deployed OptiCraft.iso to ' + args.deploy_dir)

    if args.stamp:
        with open(args.stamp, 'w') as fh:
            fh.write('ok\n')


if __name__ == '__main__':
    main()
