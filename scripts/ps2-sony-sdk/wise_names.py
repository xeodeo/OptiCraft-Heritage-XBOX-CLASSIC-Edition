"""Rename members dumped by unwise.py using the Wise install script.

Each install-file record in the script stores the member's CRC32 shortly
before its destination path, so the CRC locates the record and the next
%MAINDIR%-style string is the real name.
"""
import os, re, shutil, struct, sys, zlib

raw, script_name, out = sys.argv[1], sys.argv[2], sys.argv[3]
script = open(os.path.join(raw, script_name), "rb").read()
path_re = re.compile(rb"%[A-Z_]+%\\[\x20-\x7e]+?\x00")

placed = missing = 0
for line in open(os.path.join(raw, "_index.txt"), encoding="utf-8"):
    if " off=" not in line:
        continue
    name = line.split()[0]
    data = open(os.path.join(raw, name), "rb").read()
    if not data:
        continue
    crc = struct.pack("<I", zlib.crc32(data) & 0xffffffff)
    pos = script.find(crc)
    m = path_re.search(script, pos) if pos >= 0 else None
    if m is None or m.start() - pos > 400:
        missing += 1
        continue
    rel = m.group(0)[:-1].decode("latin-1")
    rel = re.sub(r"^%[A-Z_]+%\\", "", rel).replace("\\", "/")
    dst = os.path.join(out, rel)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    shutil.copyfile(os.path.join(raw, name), dst)
    placed += 1
print("con nombre", placed, "sin nombre", missing)
