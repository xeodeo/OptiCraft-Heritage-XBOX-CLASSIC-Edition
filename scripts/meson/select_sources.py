#!/usr/bin/env python3
"""Source discovery and backend selection for the Meson build.

Port of cmake/SourceSelection.cmake plus the per-platform source-list surgery
in cmake/ps2.cmake, cmake/wii.cmake and cmake/xbox.cmake. Emits one entry per
line, "<group>|<absolute path>", where the group names the compile-flag set the
platform's meson.build must apply:

  main      plain sources
  strict    Java StrictMath/fdlibm operation ordering (-ffp-contract=off / /fp:strict)
  minizip   minizip on newlib (USE_FILE32API) -- PS2/Wii only
  xdk       Xbox backend sources (XDK include dir last, after the modern STL)
  win32     Xbox non-backend sources (Win32 um/shared include dirs last)
  xboxstrict  Xbox strict-math sources (win32 includes + /fp:strict)
  xboxp3    Xbox XboxP3Math.c (win32 includes + /arch:IA32)
"""

import argparse
import os
import re
import sys

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/")


def R(*parts):
    return os.path.join(REPO_ROOT, *parts).replace("\\", "/")

COMMON_DIRS = ["client", "external", "java", "mods", "net", "platform", "util"]

# One implementation is selected per public facade (mcbeta_select_platform_backends).
# kind picks both the source-name alternation and which platform argument resolves it.
BACKENDS = [
    # (family, path under src/platform, source stem, kind)
    ("RenderAPI", "RenderAPI", "RenderAPI_{b}.cpp", "render"),
    ("RenderTerrainAPI", "RenderTerrainAPI", "RenderTerrainAPI_{b}.cpp", "render"),
    ("SoundManager", "audio/SoundManager", "audio/SoundManager_{b}.cpp", "sound"),
    ("StorageBackend", "storage/StorageBackend", "storage/StorageBackend_{b}.cpp", "platform"),
    ("InputBackend", "InputBackend", "InputBackend_{b}.cpp", "platform"),
    ("LegacyControlPromptBackend", "LegacyControlPromptBackend", "LegacyControlPromptBackend_{b}.cpp", "platform"),
    ("Resources", "Resources", "Resources_{b}.cpp", "platform"),
    ("Diagnostics", "Diagnostics", "Diagnostics_{b}.cpp", "platform"),
    ("GameSettingsBackend", "GameSettingsBackend", "GameSettingsBackend_{b}.cpp", "platform"),
    ("PlatformUserSettings", "PlatformUserSettings", "PlatformUserSettings_{b}.cpp", "platform"),
    ("Profiler", "Profiler", "Profiler_{b}.cpp", "platform"),
    ("ClientProfilerBackend", "ClientProfilerBackend", "ClientProfilerBackend_{b}.cpp", "platform"),
    ("ClientPlatformPolicy", "ClientPlatformPolicy", "ClientPlatformPolicy_{b}.cpp", "platform"),
    ("ScreenshotBackend", "ScreenshotBackend", "ScreenshotBackend_{b}.cpp", "platform"),
    ("RenderLightingProfile", "RenderLightingProfile", "RenderLightingProfile_{b}.cpp", "platform"),
    ("TextureResidencyPolicy", "TextureResidencyPolicy", "TextureResidencyPolicy_{b}.cpp", "platform"),
]

BACKEND_ALTS = {
    "render": "PC|GL|GX_WII|GS_PS2|D3D8_XBOX",
    "sound": "PC|WII|PS2|XBOX",
    "platform": "PC|WII|PS2|XBOX",
}

REMOTE_STATS = re.compile(
    r"[/\\](StatsSyncher|ThreadStatSyncherReceive|ThreadStatSyncherSend|MD5String|J_.*)\.cpp$")

JAVA_NETWORK = re.compile(r"[/\\]java[/\\]JavaNetwork\.cpp$")

# StrictMath ordering: Java StrictMath/fdlibm must reproduce the jar bit for bit.
STRICT_FILES = [
    "src/java/StrictMathCompat.cpp",
    "src/net/minecraft/src/Nether1165Noise.cpp",
    "src/net/minecraft/src/Nether1165Generator.cpp",
    "src/net/minecraft/src/Nether1165Features.cpp",
]
STRICT_EXTRA_XBOX = [
    "src/net/minecraft/src/Terrain1710.cpp",
    "src/net/minecraft/src/GenLayer1710.cpp",
]

MINIZIP = [
    "external/zlib/contrib/minizip/ioapi.c",
    "external/zlib/contrib/minizip/unzip.c",
]

XBOX_EXPLICIT = MINIZIP + [
    "src/pc/external/stb_vorbis.cpp",
    # The Xbox renders the world through the desktop display-list path.
    "src/pc/minecraft/RenderList.cpp",
    # Incremental terrain builder shared with the low-end PC profile.
    "src/pc/minecraft/WorldRendererPcLegacy.cpp",
    "src/pc/minecraft/RenderGlobalPcLegacyVisibility.cpp",
    "src/pc/render/PcLegacySectionCache.cpp",
    "src/pc/render/PcLegacyTerrainStaging.cpp",
    "src/pc/render/PcLegacyBlockRenderInfo.cpp",
    "src/pc/render/PcLegacyCubeMaterialInfo.cpp",
    "src/pc/render/PcLegacyMeshScheduler.cpp",
    "src/pc/render/PcLegacySectionVisibility.cpp",
    "src/pc/render/PcLegacyStaticTileEntityMesh.cpp",
    "src/pc/world/PcLegacyTickScheduler.cpp",
]

# Compatibility shims pinned so a stale glob cannot drop them (ps2.cmake).
PS2_REQUIRED_SHIMS = [
    "src/ps2/java/File_ps2.cpp",
    "src/ps2/java/Runtime_ps2.cpp",
    "src/ps2/system/Ps2Atomic.c",
    "src/ps2/system/Ps2AlignedErrno.c",
]


def glob_sources(rel_dir):
    out = []
    base = R("src", rel_dir)
    for root, _dirs, files in os.walk(base):
        for name in sorted(files):
            if name.endswith((".cpp", ".c")):
                out.append(os.path.join(root, name).replace("\\", "/"))
    return sorted(out)


def collect_common():
    out = []
    for d in COMMON_DIRS:
        out.extend(glob_sources(d))
    return out


def collect(platform_dir):
    return collect_common() + glob_sources(platform_dir)


def rel(path):
    return os.path.relpath(path, REPO_ROOT).replace(os.sep, "/")


def exclude(sources, pattern):
    rx = re.compile(pattern)
    return [s for s in sources if not rx.search(s)]


def exclude_remote_stats(sources):
    return [s for s in sources if not REMOTE_STATS.search(s)]


def select_backend(sources, family, path_stem, filename_stem, backend_kind, backend):
    alts = BACKEND_ALTS[backend_kind]
    pattern = re.compile(
        r"[/\\]platform[/\\]" + re.escape(path_stem) + r"_(" + alts + r")\.cpp$")
    kept = [s for s in sources if not pattern.search(s)]
    backend_source = R("src", "platform", filename_stem.replace("{b}", backend))
    if not os.path.exists(backend_source):
        sys.exit("%s backend source not found: %s" % (family, backend_source))
    print("%s backend: %s" % (family, backend), file=sys.stderr)
    kept.append(backend_source)
    return kept


def select_backends(sources, platform, render_backend, sound_backend):
    for family, path_stem, filename_stem, kind in BACKENDS:
        if kind == "render":
            backend = render_backend
        elif kind == "sound":
            backend = sound_backend
        else:
            backend = platform
        sources = select_backend(sources, family, path_stem, filename_stem, kind, backend)
    return sources


def strip_strict(sources, extra=()):
    strict = set(STRICT_FILES + list(extra))
    kept = [s for s in sources if rel(s) not in strict]
    return kept



def build_pc(sources, is_windows):
    if is_windows:
        sources = exclude(sources, r"[/\\]pc[/\\]linux[/\\]")
    else:
        sources = exclude(sources, r"[/\\]pc[/\\]win32[/\\]")
    sources = select_backends(sources, "PC", "PC", "PC")
    sources += [R(f) for f in MINIZIP]
    return sources


def build_ps2(sources, network, remote_debug):
    sources += [R(f) for f in MINIZIP]
    if network and not remote_debug:
        sources += sorted(
            R("external/mbedtls/library", n)
            for n in os.listdir(R("external/mbedtls/library"))
            if n.endswith(".c"))
    sources = exclude_remote_stats(sources)
    sources = select_backends(sources, "PS2", "GS_PS2", "PS2")
    if network:
        sources = exclude(sources, r"[/\\]java[/\\]JavaNetwork\.cpp$")
    else:
        sources = exclude(sources, r"[/\\]ps2[/\\]JavaNetwork_ps2\.cpp$")
    # ps2.cmake pins the shims and moves them to the end of the list.
    shims = []
    for f in PS2_REQUIRED_SHIMS:
        p = R(f)
        if f.endswith("Ps2AlignedErrno.c") and not network:
            continue
        if not os.path.exists(p):
            sys.exit("PS2 required shim not found: %s" % p)
        shims.append(p)
    sources = [s for s in sources if s not in shims]
    return sources + shims


def build_wii(sources, bringup, network):
    if bringup:
        return [R("src/wii/tools/WiiBringup.cpp"),
                R("src/wii/system/WiiConsole.cpp")]
    sources += [R(f) for f in MINIZIP]
    sources = exclude_remote_stats(sources)
    sources.append(R("src/pc/external/stb_vorbis.cpp"))
    if network:
        sources = exclude(sources, r"[/\\]java[/\\]JavaNetwork\.cpp$")
    else:
        sources = exclude(sources, r"[/\\]wii[/\\](JavaNetwork_wii|WiiNetwork)\.cpp$")
    sources = exclude(sources, r"[/\\]wii[/\\]tools[/\\]WiiBringup\.cpp$")
    return select_backends(sources, "WII", "GX_WII", "WII")


def build_xbox(sources, bringup, launcher):
    if bringup:
        return [R("src/xbox/tools/XboxBringup.cpp")]
    if launcher:
        return [R("src/xbox/tools/XboxLauncher.cpp")]
    sources = exclude(sources, r"[/\\]xbox[/\\]runtime[/\\]")
    sources = exclude(sources, r"[/\\]xbox[/\\]tools[/\\]")
    sources += [R(f) for f in XBOX_EXPLICIT]
    sources += sorted(
        R("external/zlib", n)
        for n in os.listdir(R("external/zlib"))
        if n.endswith(".c"))
    sources += sorted(
        R("external/mbedtls/library", n)
        for n in os.listdir(R("external/mbedtls/library"))
        if n.endswith(".c"))
    sources = exclude_remote_stats(sources)
    sources = exclude(sources, r"[/\\]java[/\\]JavaNetwork\.cpp$")
    return select_backends(sources, "XBOX", "D3D8_XBOX", "XBOX")


def emit(sources, platform):
    strict = set(R(f) for f in STRICT_FILES)
    if platform == "xbox":
        strict |= set(R(f) for f in STRICT_EXTRA_XBOX)

    def is_strict(s):
        return s in strict or s.startswith(REPO_ROOT + "/src/java/fdlibm/")

    xdk_rx = re.compile(r"[/\\]src[/\\]xbox[/\\]|_XBOX\.cpp$")
    runtime_rx = re.compile(r"[/\\]xbox[/\\]runtime[/\\]")
    seen = set()
    for s in sources:
        if s in seen:
            continue
        seen.add(s)
        if is_strict(s) and platform == "xbox":
            print("xboxstrict|" + s)
        elif platform == "xbox" and xdk_rx.search(s) and not runtime_rx.search(s):
            print("xdk|" + s)
        elif platform == "xbox":
            print("win32|" + s)
        elif is_strict(s):
            print("strict|" + s)
        elif platform in ("ps2", "wii") and rel(s) in MINIZIP:
            print("minizip|" + s)
        elif platform == "ps2" and rel(s) == "src/ps2/system/Ps2UsbDrivers.cpp":
            # .incbin's the IOP IRX modules; needs PS2_IRX_DIR and tracks them.
            print("usbdrv|" + s)
        elif platform == "ps2" and rel(s) == "src/ps2/system/Ps2AlignedErrno.c":
            # -fno-lto keeps its section and explicit alignment through the link.
            print("errno|" + s)
        else:
            print("main|" + s)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--platform", required=True, choices=["pc", "ps2", "wii", "xbox"])
    ap.add_argument("--os", default="", help="host system for the pc branch (windows/other)")
    ap.add_argument("--network", action="store_true")
    ap.add_argument("--remote-debug", action="store_true")
    ap.add_argument("--bringup", action="store_true")
    ap.add_argument("--launcher", action="store_true")
    args = ap.parse_args()

    if args.platform == "pc":
        sources = build_pc(collect("pc"), args.os == "windows")
    elif args.platform == "ps2":
        sources = build_ps2(collect("ps2"), args.network, args.remote_debug)
    elif args.platform == "wii":
        sources = build_wii(collect("wii"), args.bringup, args.network)
    else:
        sources = build_xbox(collect("xbox"), args.bringup, args.launcher)

    emit(sources, args.platform)


if __name__ == "__main__":
    main()
