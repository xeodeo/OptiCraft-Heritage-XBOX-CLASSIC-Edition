#!/usr/bin/env python3
"""Rewrite SSE2 data-movement instructions in a linked PE to SSE1 forms.

Pure-Python port of scripts/xbox/patch_sse2_moves.ps1. Scans executable sections
for the known byte patterns instead of parsing dumpbin output, so it runs on
Linux/macOS/Windows without MSVC tools.
"""
import bisect
import re
import struct
import sys

DISPATCHED = re.compile(r'pentium4|_filter_x86_sse2|_simd|memmove|memset|memcpy|strchr|strrchr|wcschr|strnlen|wcsnlen|__std_')


def parse_map(path):
    addrs = []
    names = []
    sym_re = re.compile(r'^\s*[0-9a-f]{4}:([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s', re.I)
    # The PS1 used: ^\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s and took group(2) as addr
    sym_re2 = re.compile(r'^\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s', re.I)
    for line in open(path, 'r', errors='ignore'):
        m = sym_re2.match(line)
        if not m:
            continue
        addr = int(m.group(2), 16)
        if addr < 0x400000:
            continue
        addrs.append(addr)
        names.append(m.group(1))
    order = sorted(range(len(addrs)), key=lambda i: addrs[i])
    addrs = [addrs[i] for i in order]
    names = [names[i] for i in order]
    return addrs, names


def lookup(addrs, names, va):
    i = bisect.bisect_right(addrs, va) - 1
    if i < 0:
        return '?'
    return names[i]


def parse_sections(data):
    pe = struct.unpack_from('<I', data, 0x3C)[0]
    num_sections = struct.unpack_from('<H', data, pe + 6)[0]
    opt_size = struct.unpack_from('<H', data, pe + 20)[0]
    image_base = struct.unpack_from('<I', data, pe + 24 + 28)[0]
    sections = []
    sec = pe + 24 + opt_size
    for _ in range(num_sections):
        va = struct.unpack_from('<I', data, sec + 12)[0] + image_base
        size = struct.unpack_from('<I', data, sec + 16)[0]
        raw = struct.unpack_from('<I', data, sec + 20)[0]
        chars = struct.unpack_from('<I', data, sec + 36)[0]
        sections.append({'va': va, 'size': size, 'raw': raw, 'chars': chars})
        sec += 40
    return sections, image_base


def va_to_off(sections, va):
    for s in sections:
        if s['va'] <= va < s['va'] + s['size']:
            return s['raw'] + (va - s['va'])
    return -1


def modrm_is_mem(modrm):
    mod = (modrm >> 6) & 3
    rm = modrm & 7
    # mod==3 => register direct
    return mod != 3


def insn_len(modrm, has_sib=False, disp32=False, disp8=False):
    # not used generally; we compute per-case
    pass


def add_truncate_stub(data, sections, cave_va, cave_used, cave_size, reg, disp32, disp_bytes):
    code = bytearray([0x9C, 0x83, 0xEC, 0x08, 0xD9, 0x3C, 0x24, 0xD9, 0x7C, 0x24, 0x02,
                      0x66, 0x81, 0x4C, 0x24, 0x02, 0x00, 0x0C, 0xD9, 0x6C, 0x24, 0x02])
    if disp32:
        code += bytes([0xDD, 0x85])
    else:
        code += bytes([0xDD, 0x45])
    code += bytes(disp_bytes)
    code += bytes([0xDB, 0x5C, 0x24, 0x04, 0xD9, 0x2C, 0x24, 0x8B, 0x44 | (reg << 3), 0x24, 0x04,
                   0x83, 0xC4, 0x08, 0x9D, 0xC3])
    if cave_va == 0 or cave_used + len(code) > cave_size:
        raise RuntimeError('XboxSse2Cave missing or full')
    va = cave_va + cave_used
    off = va_to_off(sections, va)
    if off < 0:
        raise RuntimeError('XboxSse2Cave VA not mapped')
    data[off:off + len(code)] = code
    return va, cave_used + len(code)

def modrm_mem_size(modrm, data, off, rex=False):
    # returns total bytes after modrm (sib + disp), or None if register form
    mod = (modrm >> 6) & 3
    rm = modrm & 7
    if mod == 3:
        return None
    size = 0
    if rm == 4:
        # SIB
        if off >= len(data):
            return None
        sib = data[off]
        size += 1
        base = sib & 7
        if mod == 0 and base == 5:
            size += 4
        elif mod == 1:
            size += 1
        elif mod == 2:
            size += 4
    elif mod == 0 and rm == 5:
        size += 4
    elif mod == 1:
        size += 1
    elif mod == 2:
        size += 4
    return size


def patch(path, map_path):
    data = bytearray(open(path, 'rb').read())
    sections, image_base = parse_sections(data)
    addrs, names = parse_map(map_path)

    cave_va = 0
    for a, n in zip(addrs, names):
        if n == '_XboxSse2Cave':
            cave_va = a
            break
    cave_used = 0
    cave_size = 512

    def is_dispatched(va):
        return DISPATCHED.search(lookup(addrs, names, va)) is not None

    patched = 0
    remaining = {}

    for sec in sections:
        if not (sec['chars'] & 0x20000000):  # executable
            continue
        start = sec['raw']
        end = start + sec['size']
        i = start
        while i + 4 <= end and i + 4 <= len(data):
            b0 = data[i]
            if b0 not in (0x66, 0xF2, 0xF3):
                i += 1
                continue
            b1 = data[i + 1]
            if b1 != 0x0F:
                i += 1
                continue
            b2 = data[i + 2]
            modrm_off = i + 3
            if modrm_off >= len(data):
                break
            modrm = data[modrm_off]
            mod = (modrm >> 6) & 3
            rm = modrm & 7
            is_mem = (mod != 3)
            tail = modrm_mem_size(modrm, data, modrm_off + 1)
            if tail is None:
                insn_total = 4  # prefix + 0F + op + modrm, reg-reg
            else:
                insn_total = 4 + tail
            va = sec['va'] + (i - sec['raw'])
            fn = lookup(addrs, names, va)

            handled = False
            ok = False
            op_name = None

            # only consider same cases as PS1
            if b0 == 0x66 and b2 in (0x12, 0x13):
                op_name = 'movlpd'
            elif b0 == 0xF3 and b2 == 0x7E:
                op_name = 'movq'
            elif b0 == 0x66 and b2 == 0xD6:
                op_name = 'movq'
            elif b0 == 0xF2 and b2 in (0x10, 0x11):
                op_name = 'movsd'
            elif b0 == 0x66 and b2 in (0x28, 0x29):
                op_name = 'movapd'
            elif b0 == 0x66 and b2 in (0x10, 0x11):
                op_name = 'movupd'
            elif b0 == 0x66 and b2 in (0x54, 0x55, 0x56, 0x57):
                op_name = {0x54: 'andpd', 0x55: 'andnpd', 0x56: 'orpd', 0x57: 'xorpd'}[b2]
            elif b0 == 0xF2 and b2 == 0x2C:
                op_name = 'cvttsd2si'
            elif b0 == 0x66 and b2 in (0x6E, 0x7E):
                op_name = 'movd'

            if op_name is None:
                # potential remaining SSE2-ish instruction; only warn for obvious ones
                # when it references xmm in common cases we can't prove - skip noisy scan.
                i += 1
                continue

            if is_dispatched(va):
                i += insn_total
                continue

            if op_name == 'movlpd':
                data[i] = 0x90
                ok = True
            elif op_name == 'movq' and b0 == 0xF3 and b2 == 0x7E:
                if is_mem:
                    data[i] = 0x90
                    data[i + 2] = 0x12
                    ok = True
            elif op_name == 'movq' and b0 == 0x66 and b2 == 0xD6:
                if is_mem:
                    data[i] = 0x90
                    data[i + 2] = 0x13
                    ok = True
            elif op_name == 'movsd':
                data[i] = 0x90
                if is_mem:
                    data[i + 2] = b2 + 2
                else:
                    data[i + 2] = b2 + 0x18
                ok = True
            elif op_name in ('movapd', 'movupd', 'andpd', 'andnpd', 'orpd', 'xorpd'):
                data[i] = 0x90
                ok = True
            elif op_name == 'cvttsd2si':
                # only mem form [ebp+disp] (rm==5, mod 1 or 2)
                if is_mem and rm == 5 and mod in (1, 2):
                    disp32 = (mod == 2)
                    disp_len = 4 if disp32 else 1
                    disp = data[modrm_off + 1:modrm_off + 1 + disp_len]
                    stub_va, cave_used = add_truncate_stub(data, sections, cave_va, cave_used, cave_size, (modrm >> 3) & 7, disp32, disp)
                    rel = (stub_va - (va + 5)) & 0xFFFFFFFF
                    data[i] = 0xE8
                    struct.pack_into('<I', data, i + 1, rel)
                    for k in range(5, insn_total):
                        data[i + k] = 0x90
                    ok = True
            elif op_name == 'movd':
                if is_mem and b0 == 0x66 and b2 == 0x6E:
                    data[i] = 0xF3
                    data[i + 2] = 0x10
                    ok = True
                elif is_mem and b0 == 0x66 and b2 == 0x7E:
                    data[i] = 0xF3
                    data[i + 2] = 0x11
                    ok = True

            if ok:
                patched += 1
            else:
                remaining.setdefault(fn, set()).add(op_name)

            i += max(insn_total, 1)

    open(path, 'wb').write(data)
    print('SSE2 -> SSE1 moves patched: %d (%s)' % (patched, path))
    for k in sorted(remaining):
        print('warning: SSE2 left in %s : %s' % (k, ' '.join(sorted(remaining[k]))))
    return patched


def main():
    if len(sys.argv) < 3:
        sys.exit('usage: xbox_patch_sse2.py <exe> <map>')
    patch(sys.argv[1], sys.argv[2])


if __name__ == '__main__':
    main()
