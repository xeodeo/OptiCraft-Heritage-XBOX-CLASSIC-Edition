#!/usr/bin/env python3
import os, subprocess, sys
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
build = os.path.join(root, 'build', 'ps2-release')
cross = os.path.join(build, 'ps2-cross.ini')
os.makedirs(build, exist_ok=True)
subprocess.check_call([sys.executable, os.path.join(root, 'scripts/meson/gen_cross.py'),
                       '--target', 'ps2', '--out', cross], cwd=root)
subprocess.check_call(['meson', 'setup', build, '--buildtype=release', '--cross-file', cross,
                       '-Dplatform=ps2'] + sys.argv[1:], cwd=root)
subprocess.check_call(['meson', 'compile', '-C', build], cwd=root)
