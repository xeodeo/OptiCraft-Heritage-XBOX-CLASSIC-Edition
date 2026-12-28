"""Prepares the files of the "ultima" GitHub release, the one the launcher downloads from.

usage: python -I montar_ultima.py <OptiCraft folder> <output folder> --build "28-12-2026"
                                  [--anterior <manifest.txt of the release now online>]

<OptiCraft folder>: default.xbe, data/ and one folder per version, exactly as on the console.
Output:
  subir/        what to upload, manifest.txt included. With --anterior, only what is new.
  borrar.txt    assets of the previous release that no file uses any more.

manifest.txt: "<path> <bytes> <sha256> <asset>" per file (src/xbox/tools/XboxLauncherWifi.cpp).
Nothing is uploaded and the source folder is only read. If anything is wrong it lists every
problem and writes nothing.
"""
import argparse
import hashlib
import os
import re
import shutil
import sys

# Rests of a download, logs and records of one console: never part of a release.
SKIP_EXT = {".bak", ".part", ".log", ".tmp"}
SKIP_NAMES = {"thumbs.db", "desktop.ini", "launcher.ini", "instalado.txt", "descarga.txt", "cambio.txt"}
# Files that switch on a test mode of the launcher or the game.
TEST_FILES = {"wifi-base.txt", "wifi-limpiar.txt", "prueba.txt", "autopilot.txt", "autoconnect.txt", "autocycle.txt"}
TEST_STRINGS = [b"autopilot.txt", b"autoconnect.txt", b"prueba.txt", b"menu254"]
PRIVATE_IP = re.compile(rb"(?<![0-9.])(?:10\.\d{1,3}|192\.168|172\.(?:1[6-9]|2\d|3[01]))\.\d{1,3}\.\d{1,3}(?![0-9.])")
# imagebld leaves the path of the linked .exe in the header. It names the preset, which
# is the only sure way to tell a public build from a test one.
BUILD_PATH = re.compile(rb"[\\/]bin[\\/]([A-Za-z0-9_-]+)[\\/]OptiCraft\.exe")
RELEASE_URL = b"/releases/download/ultima/"
GAME_XBES = ["OptiCraft.xbe", "OptiCraft_720p.xbe", "OptiCraft_exp.xbe", "OptiCraft_exp_720p.xbe"]
FATX_NAME = 42 - len(".part")    # FATX allows 42 characters and a download adds ".part"
MAX_ASSET = 2 * 1024 ** 3 - 1    # GitHub: under 2 GiB per file, 1000 files per release
MAX_ASSETS = 1000
MARK = "montado.txt"             # says a folder is ours and may be emptied


def check_xbe(rel, data):
    """Problems of one XBE, as text."""
    bad = []
    if data[:4] != b"XBEH":
        return [f"{rel}: no es un XBE"]
    ips = sorted({m.group().decode() for m in PRIVATE_IP.finditer(data)})
    if ips:
        bad.append(f"{rel}: lleva dentro la IP {', '.join(ips)} (build de prueba con log por red)")
    found = [s.decode() for s in TEST_STRINGS if s in data]
    if found:
        bad.append(f"{rel}: build de pruebas automaticas ({', '.join(found)})")
    preset = {m.group(1).decode() for m in BUILD_PATH.finditer(data)}
    if "/" not in rel:
        if preset != {"xbox-launcher"} or RELEASE_URL not in data:
            bad.append(f"{rel}: no es el lanzador publico (preset {', '.join(preset) or '?'})")
    elif not preset or not preset <= {"xbox-public", "xbox-public-exp"}:
        bad.append(f"{rel}: no es una build publica (preset {', '.join(preset) or '?'}, hace falta xbox-public)")
    elif ("_exp" in rel) != (preset == {"xbox-public-exp"}):
        bad.append(f"{rel}: el nombre y la build no coinciden (preset {', '.join(preset)})")
    return bad


def check_path(rel):
    bad = []
    for part in rel.split("/"):
        if not re.fullmatch(r"[\x20-\x7e]+", part) or re.search(r'["*+,:;<=>?\\|%]', part):
            bad.append(f"{rel}: caracteres que la Xbox no admite")
    if len(rel.rsplit("/", 1)[-1]) > FATX_NAME or any(len(p) > 42 for p in rel.split("/")):
        bad.append(f"{rel}: nombre demasiado largo para la Xbox (maximo {FATX_NAME})")
    if len(rel.replace(" ", "%20")) > 190:
        bad.append(f"{rel}: ruta demasiado larga para la lista")
    if "saves" in rel.lower().split("/")[:-1]:
        bad.append(f"{rel}: hay partidas guardadas en la carpeta")
    return bad


def asset_name(rel, sha):
    """GitHub turns odd characters into dots, so only safe ones. The start of the hash goes
    in the name: a new build is a new asset, the old list keeps working while the upload
    runs, and nothing has to be deleted first."""
    stem, ext = os.path.splitext(rel.replace("/", "__"))
    return re.sub(r"[^A-Za-z0-9_.-]", "_", stem) + "." + sha[:8] + ext


def read_manifest(path):
    rows = []
    with open(path, encoding="utf-8") as f:
        for line in f:
            p = line.split()
            if len(p) == 4 and not line.startswith("#"):
                rows.append(p)
    if not rows:
        sys.exit(f"{path}: no es un manifest.txt")
    return rows


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("src")
    ap.add_argument("out")
    ap.add_argument("--build", required=True, help="text shown by the launcher, for example a date")
    ap.add_argument("--anterior", help="manifest.txt of the release now online")
    a = ap.parse_args()
    src, out = os.path.abspath(a.src), os.path.abspath(a.out)
    if (out + os.sep).startswith(src + os.sep) or (src + os.sep).startswith(out + os.sep):
        sys.exit("la salida no puede estar dentro de la carpeta OptiCraft, ni al reves")
    if os.path.isdir(out) and os.listdir(out) and not os.path.exists(os.path.join(out, MARK)):
        sys.exit(f"{out} tiene cosas que no son de este script: usa una carpeta nueva")

    old = read_manifest(a.anterior) if a.anterior else []
    old_asset = {sha: asset for _, _, sha, asset in old}
    problems, rows, assets, skipped = [], [], {}, []
    for root, dirs, files in os.walk(src):
        dirs.sort()
        for name in sorted(files):
            full = os.path.join(root, name)
            rel = os.path.relpath(full, src).replace("\\", "/")
            low = name.lower()
            if low in SKIP_NAMES or os.path.splitext(low)[1] in SKIP_EXT:
                skipped.append(rel)
                continue
            if low in TEST_FILES:
                problems.append(f"{rel}: archivo de pruebas")
                continue
            problems += check_path(rel)
            size, h = os.path.getsize(full), hashlib.sha256()
            if size == 0 or size > MAX_ASSET:
                problems.append(f"{rel}: {size} bytes, GitHub no lo admite")
                continue
            with open(full, "rb") as f:
                if low.endswith(".xbe"):
                    data = f.read()
                    h.update(data)
                    problems += check_xbe(rel, data)
                else:
                    for chunk in iter(lambda: f.read(1 << 20), b""):
                        h.update(chunk)
            sha = h.hexdigest()
            # The same file in several versions (protocol tables, packs) is uploaded once.
            asset = assets.setdefault(sha, (old_asset.get(sha) or asset_name(rel, sha), full, size))[0]
            rows.append((rel, size, sha, asset))

    paths = {r[0] for r in rows}
    versions = sorted({p.split("/")[0] for p in paths if "/" in p} - {"data"})
    if "default.xbe" not in paths:
        problems.append("falta default.xbe (el lanzador)")
    if not versions:
        problems.append("no hay ninguna carpeta de version")
    if len(versions) > 13:
        problems.append("mas de 13 versiones: no caben en la lista del lanzador")
    for v in versions:
        for need in GAME_XBES + ["assets.pak"]:
            if f"{v}/{need}" not in paths:
                problems.append(f"{v}: falta {need}")
    if len(paths) != len({p.lower() for p in paths}):
        problems.append("hay nombres que solo cambian en mayusculas: en la Xbox son el mismo archivo")
    if len(assets) + 1 > MAX_ASSETS:
        problems.append(f"{len(assets)} archivos: GitHub admite {MAX_ASSETS} por release")
    names = [x[0].lower() for x in assets.values()]
    if len(names) != len(set(names)):
        problems.append("dos archivos distintos acaban con el mismo nombre de subida")
    if problems:
        print(f"NO SE HA MONTADO. {len(problems)} problemas:")
        for p in problems:
            print("  - " + p)
        sys.exit(1)

    # Only now is anything written.
    if os.path.isdir(out):
        shutil.rmtree(out)
    up = os.path.join(out, "subir")
    os.makedirs(up)
    open(os.path.join(out, MARK), "w").close()
    online = {asset for _, _, _, asset in old}
    new = [x for x in assets.values() if x[0] not in online]
    for asset, full, size in new:
        shutil.copyfile(full, os.path.join(up, asset))
    with open(os.path.join(up, "manifest.txt"), "w", newline="\n", encoding="utf-8") as f:
        f.write("# build " + a.build + "\n")
        for rel, size, sha, asset in rows:
            f.write(f"{rel.replace(' ', '%20')} {size} {sha} {asset}\n")
    # The copies are what gets uploaded: check them, not the originals.
    for asset, full, size in new:
        h = hashlib.sha256()
        with open(os.path.join(up, asset), "rb") as f:
            for chunk in iter(lambda: f.read(1 << 20), b""):
                h.update(chunk)
        if assets.get(h.hexdigest(), ("",))[0] != asset:
            sys.exit(f"{asset}: la copia salio mal, vuelve a ejecutar")
    gone = sorted(online - {x[0] for x in assets.values()})
    with open(os.path.join(out, "borrar.txt"), "w", encoding="utf-8") as f:
        f.write("".join(g + "\n" for g in gone))

    mb = 1048576
    print(f"Build: {a.build}")
    for v in versions:
        print(f"  {v}: {sum(r[1] for r in rows if r[0].startswith(v + '/')) / mb:.0f} MB")
    print(f"Subir: {len(new)} archivos + manifest.txt, {sum(x[2] for x in new) / mb:.0f} MB -> {up}")
    if gone:
        print(f"Ya no se usan: {len(gone)} (borrar.txt), se pueden borrar despues de subir manifest.txt")
    lost = sorted({r[0].split("/")[0] for r in old if "/" in r[0]} - {"data"} - set(versions))
    if lost:
        print("OJO: la release de ahora tiene y esta no: " + ", ".join(lost))
    if skipped:
        print("No incluidos: " + ", ".join(skipped))


if __name__ == "__main__":
    main()
