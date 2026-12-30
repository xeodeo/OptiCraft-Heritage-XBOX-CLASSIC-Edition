#!/usr/bin/env python3
"""Post-link PE fixups for XDK imagebld (port of scripts/xbox/patch_pe_for_imagebld.ps1).

1. Subsystem -> IMAGE_SUBSYSTEM_XBOX (14).
2. Rewrite modern MSVC TLS accesses fs:[2Ch] -> fs:[04h] (Xbox XAPI slot).
"""
import struct
import sys


def patch(path, expected_tls=-1):
    data = bytearray(open(path, 'rb').read())
    pe = struct.unpack_from('<I', data, 0x3C)[0]
    if struct.unpack_from('<I', data, pe)[0] != 0x00004550:
        raise RuntimeError('not a PE file: ' + path)
    num_sections = struct.unpack_from('<H', data, pe + 6)[0]
    opt_size = struct.unpack_from('<H', data, pe + 20)[0]
    opt = pe + 24
    if struct.unpack_from('<H', data, opt)[0] != 0x10B:
        raise RuntimeError('not PE32: ' + path)

    data[opt + 68] = 14
    data[opt + 69] = 0

    patched = 0
    sec = opt + opt_size
    for s in range(num_sections):
        if s > 0:
            sec += 40
        chars = struct.unpack_from('<I', data, sec + 36)[0]
        if (chars & 0x20000000) == 0:
            continue
        raw_size = struct.unpack_from('<I', data, sec + 16)[0]
        raw_ptr = struct.unpack_from('<I', data, sec + 20)[0]
        end = raw_ptr + raw_size - 7
        i = raw_ptr
        while i <= end:
            if data[i] != 0x64:
                i += 1
                continue
            b1 = data[i + 1]
            disp_at = -1
            if b1 == 0xA1:
                disp_at = i + 2
            elif b1 == 0x8B and (data[i + 2] & 0xC7) == 0x05:
                disp_at = i + 3
            if disp_at >= 0 and data[disp_at:disp_at + 4] == b'\x2C\x00\x00\x00':
                data[disp_at] = 0x04
                patched += 1
            i += 1

    if expected_tls >= 0 and patched != expected_tls:
        raise RuntimeError('TLS patch count %d != expected %d' % (patched, expected_tls))
    open(path, 'wb').write(data)
    print('subsystem -> XBOX, TLS fs:[2Ch] -> fs:[04h] patched: %d (%s)' % (patched, path))
    return patched


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    expected = -1
    for i, a in enumerate(sys.argv[1:]):
        if a == '--expected-tls' and i + 2 <= len(sys.argv[1:]):
            expected = int(sys.argv[1:][i + 1])
    if not args:
        sys.exit('usage: xbox_patch_pe.py <exe> [--expected-tls N]')
    patch(args[0], expected)


if __name__ == '__main__':
    main()
