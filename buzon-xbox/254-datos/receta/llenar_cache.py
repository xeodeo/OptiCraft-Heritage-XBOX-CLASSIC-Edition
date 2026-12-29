"""Fills the cache (<cache>/<sha1>) with every official file: the ones this PC has are copied, the rest downloaded.

  python -I llenar_cache.py <cache> <mcp-diff> <launcher assets>
Every file is checked against its SHA-1, so a damaged local copy is downloaded again."""
import json
import os
import sys
import urllib.request
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
from comun import OBJECTS_URL, sha1  # noqa: E402
from fuentes import INDEX_URL, INDEXES, JARS, jar_url  # noqa: E402


def get(cache, digest, url, *local):
    path = os.path.join(cache, digest)
    if os.path.exists(path):
        return 0
    for name in local:
        if os.path.isfile(name):
            data = open(name, "rb").read()
            if sha1(data) == digest:
                open(path, "wb").write(data)
                return 0
    request = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"})
    data = urllib.request.urlopen(request, timeout=60).read()
    if sha1(data) != digest:
        raise SystemExit("bad SHA-1: " + url)
    open(path, "wb").write(data)
    return len(data)


def main():
    cache, mcp, assets = sys.argv[1:4]
    os.makedirs(cache, exist_ok=True)
    total = sum(get(cache, d, jar_url(k), os.path.join(mcp, p)) for k, (d, _, p) in JARS.items())
    objects = set()
    for name, digest in INDEXES.items():
        total += get(cache, digest, INDEX_URL % (digest, name), os.path.join(assets, "indexes", name + ".json"))
        for key, entry in json.load(open(os.path.join(cache, digest), encoding="utf-8"))["objects"].items():
            # From the two newer indexes only what a recipe can need.
            if name in ("1.9", "1.16") and not key.endswith(".ogg"):
                continue
            if name == "1.9" and not ("/witch/" in key or "/thorns/" in key):
                continue
            if name == "1.16" and not any(w in key for w in (
                    "/lantern/", "/chain/", "/lodestone/", "/bell/", "/soul_sand/", "/soul_soil/", "/crossbow/", "/shield/",
                    "pigstep", "/piglin", "/hoglin/", "/zoglin/", "/strider/", "/soulspeed/", "/step/", "/dig/", "/random/")):
                continue
            objects.add(entry["hash"])
    with ThreadPoolExecutor(4) as pool:
        sizes = list(pool.map(lambda h: get(cache, h, OBJECTS_URL + h[:2] + "/" + h,
                                            os.path.join(assets, "objects", h[:2], h)), sorted(objects)))
    print("objects: %d, downloaded: %d files, %.1f MB" % (len(objects), sum(s > 0 for s in sizes),
                                                        (total + sum(sizes)) / 1048576))


if __name__ == "__main__":
    main()
