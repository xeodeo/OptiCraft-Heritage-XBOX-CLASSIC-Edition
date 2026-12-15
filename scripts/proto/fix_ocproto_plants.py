"""Re-map ground plants added in Java 1.21.5+ that erluza's .ocproto tables send as dead bush (id 32).

User 14-12 on a 26.2 server: "lots of loose desert bushes everywhere". Those were leaf litter,
bushes, wildflowers and pink petals that cover forests/meadows since 1.21.5; showing them all as
dead bushes looks wrong, so give them the closest 1.5.2 block instead.

usage: python -I fix_ocproto_plants.py <java_NNN.ocproto> <blocks.json from the server --reports>
(blocks.json: java -DbundlerMainClass=net.minecraft.data.Main -jar server.jar --reports,
 or PrismarineJS minecraft-data data/pc/<ver>/blocks.json, a list with minStateId/maxStateId:
 used for 770-775 so we don't have to download and run six server jars)
"""
import json, struct, sys

REMAP = {
    'minecraft:bush': (31, 1),             # tall grass
    'minecraft:leaf_litter': (0, 0),       # flat carpet of leaves: nothing in 1.5.2
    'minecraft:wildflowers': (37, 0),      # dandelion
    'minecraft:pink_petals': (38, 0),      # rose
    'minecraft:small_dripleaf': (31, 2),   # fern
    'minecraft:mangrove_propagule': (6, 0),
    'minecraft:firefly_bush': (31, 1),
}

def main(table, blocks):
    b = json.load(open(blocks, encoding='utf-8'))
    if isinstance(b, list):  # minecraft-data format -> same shape as the server report
        b = {'minecraft:' + x['name']: {'states': [{'id': i} for i in range(x['minStateId'], x['maxStateId'] + 1)]}
             for x in b}
    d = bytearray(open(table, 'rb').read())
    assert d[:4] == b'OCPR'
    count = struct.unpack_from('<I', d, 10)[0]
    changed = 0
    for name, (bid, meta) in REMAP.items():
        for s in b.get(name, {}).get('states', []):
            sid = s['id']
            if sid < count:
                struct.pack_into('<H', d, 22 + sid * 2, (bid << 4) | meta)
                changed += 1
    open(table, 'wb').write(d)
    print(table, 'states changed:', changed)

if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
