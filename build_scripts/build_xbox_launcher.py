#!/usr/bin/env python3
import os, subprocess, sys
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
build = os.path.join(root, 'build', 'xbox-launcher')
cross = os.path.join(build, 'xbox-cross.ini')
os.makedirs(build, exist_ok=True)
subprocess.check_call([sys.executable, os.path.join(root, 'scripts/meson/gen_cross.py'),
                       '--target', 'xbox', '--out', cross], cwd=root)
subprocess.check_call(['meson', 'setup', build, '--buildtype=release', '--cross-file', cross,
                       '-Dplatform=xbox', '-Dxbox_launcher=true', '-Dxbox_bin_subdir=xbox-launcher', '-Dxbox_netlog_host=', '-Dxbox_deploy_dir='] + sys.argv[1:], cwd=root)
# refresh build stamp before compile
stamp = os.path.join(build, 'meson-xbox', 'XboxBuildStamp.cpp')
ver = '1.7.10'
subprocess.call([sys.executable, os.path.join(root, 'scripts/meson/xbox_build_stamp.py'), stamp, ver, root])
subprocess.check_call(['meson', 'compile', '-C', build], cwd=root)
