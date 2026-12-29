#!/usr/bin/env python3
"""Build texturepacks/.modrinth-<version>.txt on the PC, so the Xbox does not have to.

Why (buzon-xbox 203, user 15-12: "no carga los packs, dice que son 1000" /
"regenera tu el txt para que no le duela a la Xbox buscar"): Modrinth lists
~1500 resource packs for 1.6.4 and nearly all of them also list newer versions.
The game's texture pack screen (texdl/GuiTexturePackDownload.cpp, tab 0) has
to page through the whole search and then ask Modrinth, pack by pack, whether
its file for this version is an old-format one. On the Xbox that took minutes.

This does the same search and the same check here, with the same rules as the
game (TexDlJson.cpp parseSearch / parseVersions, TexDl::kNewestOldFormat), and
writes the file in the game's own format: one "projectId 0|1" per line. On top
it writes the line "# opticraft-index complete", which the game's line reader
ignores; when present, the game asks Modrinth only for the packs marked 1 (a
few requests) instead of searching and checking everything.

It also writes .modrinth-<version>.json: the usable packs themselves (title,
author, icon url...) as one Modrinth search answer. The game lists that file
without a single search request (user 28-12: 1.7.10 took minutes, one new
HTTPS connection of 5-10 s per page of the search).

Only the public Modrinth API, with a generic User-Agent and nothing personal.

Usage:
  python -I scripts/port164/hacer_cache_modrinth.py [--version 1.6.4] [--out <dir>]
Default out: the 1.6.4 folder of the local ClassicXboxLoader copy.
"""
import argparse
import json
import re
import sys
import time
import urllib.parse
import urllib.request
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

API = "https://api.modrinth.com/v2"
USER_AGENT = "OptiCraft-pack-index"
# Same as TexDl::kNewestOldFormat in TexDlJson.h (newest version whose packs
# the converter takes). Keep both in step.
NEWEST_OLD_FORMAT = (1, 8, 9)
HEADER = "# opticraft-index complete"
DEFAULT_OUT = Path(r"C:/Users/xeodeo/Downloads/ClassicXboxLoader/downloads/OptiCraft_extracted/OptiCraft/1.6.4/texturepacks")


def get_json(url: str):
    for attempt in range(5):
        try:
            req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT, "Accept": "application/json"})
            with urllib.request.urlopen(req, timeout=30) as resp:
                return json.loads(resp.read().decode("utf-8"))
        except urllib.error.HTTPError as e:
            if e.code == 429:  # rate limit: wait as Modrinth asks
                time.sleep(int(e.headers.get("X-Ratelimit-Reset", "10")) + 1)
                continue
            if attempt == 4:
                raise
        except (urllib.error.URLError, TimeoutError):
            if attempt == 4:
                raise
        time.sleep(2 * (attempt + 1))
    raise RuntimeError(url)


def split_version(v: str):
    """TexDlJson.cpp splitVersion: (parts, plain)."""
    parts = [0, 0, 0]
    if not v:
        return parts, False
    w = v.find("w")
    if 0 < w <= 2:  # snapshot "23w13a"
        year = int(re.match(r"\d*", v[:w]).group() or 0)
        parts[0] = 1
        parts[1] = 13 if year >= 18 else 0
        return parts, False
    if not v[0].isdigit():
        return parts, False
    index = 0
    for c in v:
        if index >= 3:
            break
        if c.isdigit():
            parts[index] = parts[index] * 10 + int(c)
        elif c == ".":
            index += 1
            if index >= 3:
                break
        else:
            return parts, False
    return parts, True


def newer_than_old_format(parts) -> bool:
    return tuple(parts) > NEWEST_OLD_FORMAT


def version_newer(a: str, b: str) -> bool:
    pa, oka = split_version(a)
    if not oka:
        return False
    pb, okb = split_version(b)
    if not okb:
        return True
    return tuple(pa) > tuple(pb)


def search_all(game_version: str):
    facets = json.dumps([["project_type:resourcepack"], [f"versions:{game_version}"]], separators=(",", ":"))
    hits, offset, total = [], 0, None
    while total is None or offset < total:
        url = f"{API}/search?limit=100&index=downloads&offset={offset}&facets={urllib.parse.quote(facets)}"
        page = get_json(url)
        total = page.get("total_hits", 0)
        got = page.get("hits", [])
        if not got:
            break
        hits.extend(got)
        offset += 100
    return hits


def check_file(project_id: str, game_version: str) -> bool:
    """parseVersions + the game's verify rule: newest version listing ours, primary file."""
    url = f"{API}/project/{project_id}/version?game_versions={urllib.parse.quote(json.dumps([game_version]))}"
    versions = get_json(url)
    best = None
    for v in versions:
        gvs = [g for g in (v.get("game_versions") or []) if g]
        if game_version not in gvs:
            continue
        files = v.get("files") or []
        pick = next((f for f in files if f.get("primary") and f.get("url")), None)
        if pick is None:
            pick = next((f for f in files if str(f.get("filename", "")).lower().endswith(".zip") and f.get("url")), None)
        if pick is None:
            continue
        if best is None or (v.get("date_published") or "") > (best.get("date_published") or ""):
            best = v
    if best is None:
        return False
    newest, modern = "", False
    for g in best.get("game_versions") or []:
        if not g:
            continue
        if version_newer(g, newest):
            newest = g
        parts, _ = split_version(g)
        if parts[0] > 1 or (parts[0] == 1 and parts[1] >= 13):
            modern = True
    parts = [0, 0, 0]
    idx = 0
    for c in newest:  # GuiTexturePackDownload.cpp: digits and dots of the newest one
        if c.isdigit():
            parts[idx] = parts[idx] * 10 + int(c)
        elif c == "." and idx < 2:
            idx += 1
        else:
            break
    return not modern and not newer_than_old_format(parts)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--version", default="1.6.4")
    ap.add_argument("--out", type=Path, default=DEFAULT_OUT)
    args = ap.parse_args()

    hits = search_all(args.version)
    print(f"Modrinth: {len(hits)} packs list {args.version}")
    results = {}
    candidates = []
    for h in hits:
        pid = h.get("project_id")
        if not pid or pid in results:
            continue
        newer = any(newer_than_old_format(split_version(g)[0]) for g in (h.get("versions") or []))
        if newer:
            candidates.append(pid)
            results[pid] = None
        else:
            results[pid] = True  # only old versions listed: the game keeps it without asking
    print(f"  old-format only: {sum(1 for v in results.values() if v)}, to check: {len(candidates)}")

    def work(pid):
        try:
            return pid, check_file(pid, args.version)
        except Exception as e:  # one broken project must not stop the index
            print(f"  {pid}: {e}")
            return pid, None

    with ThreadPoolExecutor(max_workers=4) as pool:
        for i, (pid, ok) in enumerate(pool.map(work, candidates), 1):
            results[pid] = ok
            if i % 100 == 0:
                print(f"  checked {i}/{len(candidates)}")

    failed = [pid for pid, ok in results.items() if ok is None]
    args.out.mkdir(parents=True, exist_ok=True)
    path = args.out / f".modrinth-{args.version}.txt"
    lines = []
    # The header only if every pack got an answer: otherwise the game would
    # trust an index with holes. Unanswered ones are left out (the game asks).
    if not failed:
        lines.append(HEADER)
    lines += [f"{pid} {1 if ok else 0}" for pid, ok in results.items() if ok is not None]
    path.write_bytes(("\n".join(lines) + "\n").encode("ascii"))
    good = sum(1 for ok in results.values() if ok)
    if not failed:
        usable, seen = [], set()
        for h in hits:  # already sorted by downloads
            pid = h.get("project_id")
            if not pid or not results.get(pid) or pid in seen:
                continue
            seen.add(pid)
            usable.append({"project_id": pid, "slug": h.get("slug") or "", "title": h.get("title") or "",
                           "author": h.get("author") or "", "description": (h.get("description") or "")[:200],
                           "icon_url": h.get("icon_url") or "", "downloads": h.get("downloads") or 0,
                           "follows": h.get("follows") or 0})
        doc = {"hits": usable, "offset": 0, "total_hits": len(usable)}
        jpath = args.out / f".modrinth-{args.version}.json"
        jpath.write_bytes(json.dumps(doc, ensure_ascii=False, separators=(",", ":")).encode("utf-8"))
        print(f"{jpath}: {len(usable)} packs, {jpath.stat().st_size} bytes")
    print(f"{path}: {len(lines)} lines, {good} usable, {len(failed)} without answer"
          + ("" if failed else " (complete)"))
    return 0 if not failed else 1


if __name__ == "__main__":
    sys.exit(main())
