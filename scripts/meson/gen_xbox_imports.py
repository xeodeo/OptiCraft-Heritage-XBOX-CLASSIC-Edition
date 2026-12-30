#!/usr/bin/env python3
"""Generate the Xbox Win32 import-thunk .asm (port of scripts/xbox/gen_imports.ps1)."""
import sys


def main():
    if len(sys.argv) < 3:
        sys.exit('usage: gen_xbox_imports.py <XboxImports.txt> <out.asm>')
    src, out = sys.argv[1], sys.argv[2]
    lines = ['.386', '.model flat', '.data']
    for raw in open(src, 'r', errors='ignore'):
        name = raw.strip()
        if not name or name.startswith('#'):
            continue
        lines.append('PUBLIC __imp__%s' % name)
        lines.append('__imp__%s DWORD OFFSET %s' % (name, name))
    lines.append('END')
    with open(out, 'w', newline='\n') as fh:
        fh.write('\n'.join(lines) + '\n')


if __name__ == '__main__':
    main()
