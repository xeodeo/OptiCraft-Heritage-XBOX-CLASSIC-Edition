"""What each recipe costs: bytes and requests to download, and the biggest thing that has to be in memory.

  python -I medir.py <recipes folder> <cache> [--red]
--red asks the real servers: every R range (checking the SHA-1 of the pieces inside) and, over one kept-open connection, the
size of every object. Nothing is written."""
import http.client
import os
import struct
import sys
import time
import urllib.parse
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
import comun as c  # noqa: E402

MB = 1048576
HEADERS = {"User-Agent": "Mozilla/5.0"}


def pcm_bytes(ogg):
    """Decoded 16-bit size before the shrink: channels from the first page, samples from the last granule."""
    channels = ogg[ogg.index(b"\x01vorbis") + 11]
    last = ogg.rindex(b"OggS")
    return struct.unpack("<q", ogg[last + 6:last + 14])[0] * channels * 2


def main():
    folder, cache = sys.argv[1:3]
    everything, jar_ranges = {}, {}
    for pak in ("1.2.5", "1.5.2", "1.6.4", "1.7.10", "newfeatures"):
        path = os.path.join(folder, pak + ".receta")
        head, S, R, P, O, N, entries = c.read_recipe(path)
        entries = list(entries)
        jars = {}
        for jar, _, size in R:
            jars.setdefault(jar, [0, 0])
            jars[jar][0] += 1
            jars[jar][1] += size
        ranged, objects = sum(r[2] for r in R), sum(o[0] for o in O)
        everything.update({o[1]: o[0] for o in O})
        for jar, offset, size in R:
            jar_ranges.setdefault((S[jar][2], offset, size), (S, P, jar))
        print("%-12s jars %5.2f MB in %d requests (whole jars %.1f MB), objects %6.2f MB in %d requests, ours %.0f KB, "
              "total %.1f MB" % (pak, ranged / MB, len(R), sum(s[0] for s in S) / MB, objects / MB, len(O),
                                 sum(n[0] for n in N) / 1024, (ranged + objects + sum(n[0] for n in N)) / MB))
        for i, s in enumerate(S):
            print("             %s %d requests %.2f MB" % (s[2].split("/")[-1] + " " + s[1][:8], jars[i][0], jars[i][1] / MB))
        sounds = [(pcm_bytes(open(os.path.join(cache, O[int(e[2][0][1:])][1]), "rb").read()), O[int(e[2][0][1:])][0], e[1])
                  for e in entries if e[0] == "A" and e[2][0][0] == "O"]
        copies = max((O[int(e[2][0][1:])][0], e[1]) for e in entries if e[0] == "C" and e[2][0][0] == "O") if O else (0, "")
        sheets = max(((e[2][0] * e[2][1] * 4, e[1]) for e in entries if e[0] == "H"), default=(0, ""))
        texts = [(sum({op[1]: (P if op[1][0] == "P" else O)[int(op[1][1:])][3 if op[1][0] == "P" else 0]
                       for op in e[3] if op[0] != "X"}.values()), e[1]) for e in entries if e[0] == "T"]
        if sounds:
            print("             biggest decoded sound %.2f MB (%s), of %d; over 1 MB: %d; seconds of sound %.0f" % (
                max(sounds)[0] / MB, max(sounds)[2], len(sounds), sum(s[0] > MB for s in sounds),
                sum(s[0] for s in sounds) / 2 / 44100))
            print("             biggest .ogg to decode %.0f KB" % (max(s[1] for s in sounds) / 1024))
        print("             biggest copy %.2f MB (%s); biggest sheet %.0f KB; biggest text sources %.0f KB (%s); "
              "biggest jar piece %.0f KB" % (copies[0] / MB, copies[1], sheets[0] / 1024, max(texts, default=(0, ""))[0] / 1024,
                                            max(texts, default=(0, ""))[1], max(p[3] for p in P) / 1024))
    print("all versions together: objects %.1f MB (%d)" % (sum(everything.values()) / MB, len(everything)))
    if "--red" not in sys.argv:
        return
    start, good, conns = time.time(), 0, {}
    for (url, offset, size), (S, P, jar) in jar_ranges.items():
        u = urllib.parse.urlsplit(url)
        conn = conns.setdefault(u.netloc, http.client.HTTPSConnection(u.netloc, timeout=60))
        conn.request("GET", u.path, headers={**HEADERS, "Range": "bytes=%d-%d" % (offset, offset + size - 1)})
        r = conn.getresponse()
        data = r.read()
        assert r.status == 206 and len(data) == size, (url, r.status)
        for s, off, csize, _, method, digest in P:
            if s == jar and offset <= off and off + csize <= offset + size:
                assert c.sha1(c.inflate(data[off - offset:off - offset + csize], method)) == digest
                good += 1
    print("ranges asked: %d, pieces checked: %d, %.1f s" % (len(jar_ranges), good, time.time() - start))
    start, conn, opened = time.time(), http.client.HTTPSConnection("resources.download.minecraft.net", timeout=60), 1
    for digest, size in everything.items():
        for attempt in range(3):
            try:
                conn.request("HEAD", "/%s/%s" % (digest[:2], digest), headers=HEADERS)
                r = conn.getresponse()
                r.read()
                break
            except (http.client.HTTPException, OSError):
                conn.close()  # The server ended the kept-open connection: open another.
                opened += 1
        assert r.status == 200 and int(r.headers["Content-Length"]) == size, (digest, r.status)
    print("objects there with the right size: %d, connections: %d, %.1f s" % (len(everything), opened, time.time() - start))


if __name__ == "__main__":
    main()
