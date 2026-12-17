# Writes the Xbox server list (servers.dat: UNCOMPRESSED NBT, like Java 1.5.2 CompressedStreamTools.read; {servers:[{name,ip,version}]}),
# the format GuiMultiplayer::loadServerList / ServerNBTStorage reads.
# Usage: python -I hacer_servers_dat.py out.dat [existing.dat]  (keeps the entries of existing.dat)
import gzip, struct, sys

PC = "192.168.0.18"
SERVERS = [
    ("1.6.4 pruebas",  f"{PC}:25574", 78),
    ("1.5.2 normal",   f"{PC}:25571", 61),
    ("1.5.2 vitrina",  f"{PC}:25570", 61),
    ("1.20.1",         f"{PC}:25569", 763),
    ("26.2",           f"{PC}:25568", 776),
    ("1.8.9",          f"{PC}:25567", 47),
    ("1.12.2",         f"{PC}:25566", 340),
    ("1.2.5",          f"{PC}:25565", 29),
]

def s(v): b = v.encode("utf-8"); return struct.pack(">H", len(b)) + b

def read_existing(path):
    out = []
    data = open(path, "rb").read()
    if data[:2] == b"\x1f\x8b": data = gzip.decompress(data)
    i = 0
    def rd(n):
        nonlocal i; v = data[i:i+n]; i += n; return v
    def rstr(): (n,) = struct.unpack(">H", rd(2)); return rd(n).decode("utf-8")
    def payload(t):
        if t == 1: return rd(1)[0]
        if t == 2: return struct.unpack(">h", rd(2))[0]
        if t == 3: return struct.unpack(">i", rd(4))[0]
        if t == 4: return struct.unpack(">q", rd(8))[0]
        if t == 5: return struct.unpack(">f", rd(4))[0]
        if t == 6: return struct.unpack(">d", rd(8))[0]
        if t == 8: return rstr()
        if t == 9:
            et = rd(1)[0]; (n,) = struct.unpack(">i", rd(4)); return [payload(et) for _ in range(n)]
        if t == 10:
            d = {}
            while True:
                tt = rd(1)[0]
                if tt == 0: return d
                k = rstr(); d[k] = payload(tt)
        raise ValueError(t)
    assert rd(1)[0] == 10; rstr(); root = payload(10)
    for e in root.get("servers", []):
        out.append((e.get("name", "?"), e.get("ip", ""), e.get("version", 29)))
    return out

servers = list(SERVERS)
if len(sys.argv) > 2:
    have = {ip for _, ip, _ in servers}
    for e in read_existing(sys.argv[2]):
        if e[1] not in have:
            servers.append(e)

body = b""
for name, ip, ver in servers:
    body += b"\x08" + s("name") + s(name) + b"\x08" + s("ip") + s(ip) + b"\x03" + s("version") + struct.pack(">i", ver) + b"\x00"
nbt = b"\x0a" + s("") + b"\x09" + s("servers") + b"\x0a" + struct.pack(">i", len(servers)) + body + b"\x00"
open(sys.argv[1], "wb").write(nbt)
print(len(servers), "servidores ->", sys.argv[1])
for n, ip, v in servers: print(" ", n, ip, v)
