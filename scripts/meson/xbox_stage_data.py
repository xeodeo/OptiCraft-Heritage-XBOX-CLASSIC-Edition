#!/usr/bin/env python3
"""Stage Xbox game data into the ISO dir (port of the xbox-data target)."""
import argparse
import os
import shutil


def copytree_if_different(src, dst):
    if not os.path.isdir(src):
        return
    for root, dirs, files in os.walk(src):
        rel = os.path.relpath(root, src)
        out_root = dst if rel == '.' else os.path.join(dst, rel)
        os.makedirs(out_root, exist_ok=True)
        for name in files:
            s = os.path.join(root, name)
            d = os.path.join(out_root, name)
            if not (os.path.exists(d) and os.path.getsize(d) == os.path.getsize(s) and open(s,'rb').read() == open(d,'rb').read()):
                shutil.copy2(s, d)


def rm_tree(path):
    if os.path.isdir(path):
        shutil.rmtree(path)
    elif os.path.exists(path):
        os.remove(path)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--src-root', required=True)
    ap.add_argument('--iso-dir', required=True)
    ap.add_argument('--data-dir', default='data')
    ap.add_argument('--assets-pak', default='')
    ap.add_argument('--stamp', required=True)
    args = ap.parse_args()

    src = args.src_root
    iso_dir = args.iso_dir
    os.makedirs(iso_dir, exist_ok=True)
    data_dir = args.data_dir if os.path.isabs(args.data_dir) else os.path.join(src, args.data_dir)
    assets_pak = args.assets_pak if args.assets_pak and os.path.exists(args.assets_pak) else ''

    if assets_pak:
        rm_tree(os.path.join(iso_dir, 'data'))
        proto = os.path.join(src, 'resources', 'proto')
        if os.path.isdir(proto):
            copytree_if_different(proto, os.path.join(iso_dir, 'data', 'resources', 'proto'))
        shutil.copy2(assets_pak, os.path.join(iso_dir, 'assets.pak'))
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
        print("Xbox build: no game data at '%s'" % data_dir)

    with open(args.stamp, 'w') as fh:
        fh.write('ok\n')


if __name__ == '__main__':
    main()
