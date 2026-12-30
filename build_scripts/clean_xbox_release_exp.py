#!/usr/bin/env python3
import os, shutil
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
p = os.path.join(root, 'build', 'xbox-release-exp')
if os.path.isdir(p):
    shutil.rmtree(p)
    print('removed', p)
else:
    print('nothing to clean:', p)
