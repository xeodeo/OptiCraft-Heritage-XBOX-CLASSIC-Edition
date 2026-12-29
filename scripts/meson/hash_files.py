#!/usr/bin/env python3
"""Stable hash over a list of files (used to recompile IRX-embedding TUs)."""
import hashlib
import sys

h = hashlib.sha256()
for path in sys.argv[1:]:
    with open(path, 'rb') as fh:
        h.update(fh.read())
print(h.hexdigest()[:16])
