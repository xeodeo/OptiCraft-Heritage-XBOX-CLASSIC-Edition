"""Compare two Nether dumps (NetherDump.java vs dump_cpp.exe, or two C++ builds).

Prints, for the whole area:
  biome      columns whose biome (BiomeManager at y=64) differs
  column     columns with any block difference in y 0..127
  height     columns whose top floor differs (highest y < 127 with a solid
             block and air right above it; -1 if none)
  blocks     single block differences
and the first few differing columns for debugging.

usage: python -I compare.py a.bin b.bin
"""
import struct
import sys

NAMES = ["air", "netherrack", "lava", "bedrock", "soul_sand", "soul_soil", "gravel", "blackstone",
         "basalt", "crimson_nylium", "warped_nylium", "magma_block", "nether_wart_block", "warped_wart_block",
         "fire", "soul_fire", "glowstone", "brown_mushroom", "red_mushroom", "nether_quartz_ore",
         "nether_gold_ore", "ancient_debris", "crimson_roots", "warped_roots", "nether_sprouts", "crimson_fungus",
         "warped_fungus", "crimson_stem", "warped_stem", "shroomlight", "weeping_vines", "weeping_vines_plant",
         "twisting_vines", "twisting_vines_plant"]


def load(path):
    with open(path, "rb") as f:
        raw = f.read()
    if raw[:4] != b"N165":
        raise SystemExit(f"{path}: not a N165 dump")
    seed, cmin, count = struct.unpack_from("<qii", raw, 4)
    return seed, cmin, count, memoryview(raw)[20:]


def floor_height(col):
    for y in range(126, -1, -1):
        b = col[y]
        if b not in (0, 2) and col[y + 1] == 0:
            return y
    return -1


def main():
    sa, ca, na, da = load(sys.argv[1])
    sb, cb, nb, db = load(sys.argv[2])
    if (sa, ca, na) != (sb, cb, nb):
        raise SystemExit(f"different areas: {(sa, ca, na)} vs {(sb, cb, nb)}")
    size = na * 16
    biome = column = height = blocks = 0
    shown = 0
    for i in range(size * size):
        ra = da[i * 129:(i + 1) * 129]
        rb = db[i * 129:(i + 1) * 129]
        if ra[0] != rb[0]:
            biome += 1
        ca_, cb_ = ra[1:], rb[1:]
        if ca_ != cb_:
            column += 1
            diff = [y for y in range(128) if ca_[y] != cb_[y]]
            blocks += len(diff)
            if floor_height(ca_) != floor_height(cb_):
                height += 1
            if shown < 8:
                x = i % size + ca * 16
                z = i // size + ca * 16
                y = diff[0]
                print(f"  x={x} z={z} first y={y}: {NAMES[ca_[y]] if ca_[y] < len(NAMES) else ca_[y]}"
                      f" vs {NAMES[cb_[y]] if cb_[y] < len(NAMES) else cb_[y]} ({len(diff)} blocks)")
                shown += 1
    total = size * size
    print(f"seed {sa} area {size}x{size}: biome {biome}/{total}, column {column}/{total}, "
          f"height {height}/{total}, blocks {blocks}/{total * 128}")


if __name__ == "__main__":
    main()
