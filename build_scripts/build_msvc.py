#!/usr/bin/env python3
import os, subprocess, sys
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
build = os.path.join(root, 'build', 'msvc-release')
env = os.environ.copy()
env.setdefault('CC', 'clang-cl')
env.setdefault('CXX', 'clang-cl')
subprocess.check_call(['meson', 'setup', build, '--buildtype=release', '-Dplatform=pc'] + sys.argv[1:], cwd=root, env=env)
subprocess.check_call(['meson', 'compile', '-C', build], cwd=root, env=env)
