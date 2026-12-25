"""Compare two 1.7.10 dumps (Gen1710Dump.java vs dump_cpp.exe).
usage: python -I compare.py a.bin b.bin"""
import struct, sys

def load(p):
    raw = open(p, 'rb').read()
    magic = raw[:4]
    seed, a, b = struct.unpack_from('<qii', raw, 4)
    return magic, seed, a, b, raw[20:]

ma, sa, a1, b1, da = load(sys.argv[1])
mb, sb, a2, b2, db = load(sys.argv[2])
if (ma, sa, a1, b1) != (mb, sb, a2, b2):
    sys.exit(f'header differs: {(ma, sa, a1, b1)} vs {(mb, sb, a2, b2)}')
if ma == b'B171':
    size = b1
    q = (size >> 2) ** 2
    for name, off, n, w in (('1:4', 0, q, size >> 2), ('1:1', q, size * size, size)):
        diff = [i for i in range(n) if da[off + i] != db[off + i]]
        print(f'{name}: {len(diff)} of {n} differ')
        for i in diff[:8]:
            print(f'   x={i % w} z={i // w}: {da[off + i]} vs {db[off + i]}')
elif ma == b'T171':
    count = b1
    per = 256 + 512 + 65536 * 2
    bio = col = blk = top = tall = 0
    first = []
    for c in range(count * count):
        o = c * per
        A, B = da[o:o + per], db[o:o + per]
        if A == B:
            continue
        bio += sum(1 for i in range(256) if A[i] != B[i])
        top += sum(1 for i in range(256) if A[256 + 2 * i:258 + 2 * i] != B[256 + 2 * i:258 + 2 * i])
        ia, ib = A[768:768 + 65536], B[768:768 + 65536]
        ma_, mb_ = A[768 + 65536:], B[768 + 65536:]
        for x in range(16):
            for z in range(16):
                base = (x << 12) | (z << 8)
                # Columns Java builds above y=127 are cut on purpose (128-high world, buzon 227):
                # their surface starts higher in Java, so skip them and count them apart.
                # Tops are written per (z, x) in Java's dump order.
                jtop = struct.unpack_from('<h', A, 256 + 2 * (z * 16 + x))[0]
                if jtop > 127:
                    tall += 1
                    continue
                d = [y for y in range(128) if ia[base + y] != ib[base + y] or ma_[base + y] != mb_[base + y]]
                if d:
                    col += 1
                    blk += len(d)
                    if len(first) < 8:
                        cx, cz = c % count + a1, c // count + a1
                        y = d[0]
                        first.append(f'   chunk {cx},{cz} x={x} z={z} y={y}: {ia[base+y]}:{ma_[base+y]} vs {ib[base+y]}:{mb_[base+y]} ({len(d)} blocks)')
    print(f'biome cells differ {bio}, top y differs {top}, columns differ (y<128) {col}, blocks differ {blk}, '
          f'columns above 127 in the first dump (skipped) {tall}')
    print('\n'.join(first))
