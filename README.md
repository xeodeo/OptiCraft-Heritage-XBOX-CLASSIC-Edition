# OptiCraft Heritage

OptiCraft Heritage is a heavily modified, clean-room C++ implementation of classic Minecraft-era gameplay designed around portability, low-end hardware, and console-specific optimization.

This repository is not intended to be a line-for-line source translation. The runtime, platform layers, rendering paths, input backends, storage systems, user interface, asset loading, memory policies, and console support have been extensively reworked for the needs of this project.

## Project goals

- Keep the implementation portable across desktop PC, PlayStation 2, and Nintendo Wii.
- Preserve the intended classic gameplay and visual behavior where practical while allowing platform-specific adaptations.
- Run on constrained hardware through aggressive memory, rendering, chunk, and asset-loading optimizations.
- Keep platform code isolated behind explicit backends instead of scattering host-specific logic through the game code.
- Maintain a debuggable and production-oriented C++17 codebase.

## Clean-room implementation

OptiCraft Heritage is developed as a clean-room implementation. The project code is independently implemented in C/C++ and is heavily modified around its own runtime and platform architecture.

The project does not rely on original proprietary game source code as part of its implementation. Compatibility-oriented behavior may be reproduced from observable behavior, documented formats, protocol behavior, and independently developed interfaces.

This project is not affiliated with, endorsed by, or sponsored by Mojang Studios or Microsoft.

## Supported targets

### PC

The desktop build uses SDL2, OpenGL, and the shared platform abstraction layer. A dedicated 32-bit legacy profile is available for older SSE2-class CPUs and legacy OpenGL hardware.

### PlayStation 2

The PS2 build uses a native platform backend with PS2SDK support, GS-specific rendering, console-aware memory policies, asynchronous asset loading, platform storage, controller input, and optional VU-assisted terrain paths.

It also uses the console crafting menu written for the Xbox port (option *Console Crafting*, on by default: Square or a workbench), with the DualShock button icons, and its buttons follow the Xbox layout: Cross jump, Circle drop, Triangle inventory, Square crafting, R2 attack, L2 use, L1/R1 hotbar, L3 sneak, R3 camera.

The expected USB application directory is:

```text
mass:/OptiCraftHeritage/
```

### Nintendo Wii

The Wii build uses devkitPPC/libogc and a native GX rendering path. The Homebrew Channel layout remains:

```text
apps/OptiCraft/
```

### Original Xbox

<p align="center"><img src="scripts/xbox/media/cover.png" alt="OptiCraft by xeodeo — Xbox" width="256"></p>

The Xbox build targets the retail console (733 MHz Pentium III, 64 MB, NV2A) and runs both on hardware and in [xemu](https://xemu.app). It is compiled with Visual Studio 2022 (C++17, `/arch:SSE`) and linked against the Xbox Development Kit (XDK 5849).

It provides:

- a Direct3D 8 fixed-function renderer;
- XInput controller input;
- DirectSound audio on the MCPX APU (stereo, or Dolby Digital 5.1 from the options);
- saves on the title drive `T:` (`E:\TDATA\FFFF4F43`);
- 480p (`default.xbe`) or 720p progressive (`OptiCraft_720p.xbe`, same program; needs component video and 720p enabled in the dashboard);
- dashboard artwork and the title name "OptiCraft by xeodeo";
- two-player split screen with independent screens per player (second controller, START to join; Limited or Island worlds);
- a console-style crafting menu (option *Console Crafting*: X or a workbench; also available on PS2) and Xbox controller icons in every menu hint;
- experimental multiplayer against Minecraft 1.2.5 servers (`online-mode=false`) over the console's network;
- the OptiJuegos additions: bed respawn, creative inventory with tabs, world size Infinite / Limited / Island, Stronghold Locator and Rei Minimap waypoints;
- a normal build and an experimental performance build (chunks generated and loaded on a background thread: `OptiCraft_exp.xbe`, `OptiCraft_exp_720p.xbe`).

It runs at about 60 FPS on the console at a 2-chunk render distance, with 28-33 MB of RAM free.

Launch `default.xbe` (or `OptiCraft_720p.xbe`) from a folder on the hard disk, with the `data/` folder next to it, or boot `OptiCraft.iso` in xemu. Prebuilt releases: <https://github.com/xeodeo/OptiCraft-Heritage-XBOX-CLASSIC-Edition/releases>.

## Source layout

```text
src/
  client/       Client-side shared code
  java/         Java compatibility/runtime helpers
  net/          Game implementation
  platform/     Shared platform interfaces and backend selection
  pc/           Desktop-specific implementation
  ps2/          PlayStation 2 implementation
  wii/          Nintendo Wii implementation
  util/         Shared utility code

meson/          Platform Meson build branches and config
scripts/meson/  Meson helpers (source selection, cross files, post-link)
build_scripts/  Python build/clean entry scripts
external/       Third-party dependencies
```

Platform targets deliberately select one implementation for each public backend. This keeps PC, PS2, and Wii implementations from accidentally entering the same link target.

## Building

Meson + Ninja are required (Python 3 for the build helpers). The Python scripts under `build_scripts/` configure and build the common targets (they default to clang/clang++ for desktop where applicable).

### Desktop

```text
python3 build_scripts/build_linux.py        # release
python3 build_scripts/build_linux_debug.py  # debug
```

Or manually:

```text
CC=clang CXX=clang++ meson setup build -Dplatform=pc --buildtype=release
ninja -C build
```

### 32-bit / legacy PC

Use a 32-bit toolchain/multilib setup. The legacy preset is selected with `-Dpc_legacy_build=true` on a 32-bit build (see `build_scripts/`).

### PlayStation 2

```text
python3 build_scripts/build_ps2.py        # release
python3 build_scripts/build_ps2_debug.py  # debug
```

Asset staging remains a separate step so large runtime data is not recopied after every link (`ninja -C build/ps2-release ps2-data.stamp`).

### Nintendo Wii

```text
python3 build_scripts/build_wii.py        # release
python3 build_scripts/build_wii_debug.py  # debug
```

Use `build_wii_bringup.py` for the minimal hardware/toolchain bring-up target (`ninja -C build/wii-release wii-data.stamp` stages data).

### Original Xbox

The Xbox build needs the Microsoft Xbox Development Kit. It is **not** included in this repository and must never be committed to it. The build was developed with **XDK 5849**, which is preserved in the Internet Archive collection <https://archive.org/details/xbox-sdks> (archive `2005-03 - 5849.6, 5849.17 - RecoveryEXE, SDK.7z`).

The XDK does not have to be installed; its installer expects Visual Studio .NET 2003 and Windows XP. The build only uses the XDK's headers, libraries and tools, taken straight from the installer's payload:

1. Download the archive above and unpack it with 7-Zip. It contains `XDKSetup5849.17.exe`.
2. Unpack the installer itself with 7-Zip into a folder of your choice:

   ```text
   7z x XDKSetup5849.17.exe -o<xdk>\sdk
   ```

   The XDK proper ends up in `<xdk>\sdk\XDK\xbox` (`bin\`, `include\`, `lib\`). That folder is all the build uses:
   - the XDK linker (`bin\vc71\Link.Exe`);
   - `imagebld.exe`;
   - the XAPI, Direct3D 8, DirectSound and XNet libraries.
3. Point `XBOX_XDK_ROOT` at that folder.

Tested with: Windows 10 Pro 22H2, **Visual Studio 2022 Community 17.14** (MSVC 14.44, workload *Desktop development with C++* with the x86 build tools), **Windows SDK 10.0.26100**, Ninja 1.13, XDK 5849, extract-xiso 2.7.1, xemu 0.8.136 and a softmodded retail console (Meson + Python build scripts). The full list of versions and of the technologies used is in [docs/XBOX_PORT.md](docs/XBOX_PORT.md#tested-environment).

Other requirements:

- **Visual Studio 2022** with the C++ x86 tools and the Windows 10 SDK (for the static UCRT).
- **[extract-xiso](https://github.com/XboxDev/extract-xiso)** to pack the ISO. Put it on `PATH` or in `XBOX_TOOLS`, or pass `-DXBOX_EXTRACT_XISO=...`.
- **Game data** (`assets/`, `resources/`). It is not in the repository either. Copy it into `data/` at the repository root, which is ignored by git; the build stages it into the ISO automatically. A different location can be passed as `-DXBOX_DATA_DIR=...`. **Step by step for 1.2.5, 1.5.2, 1.6.4 and 1.7.10** (textures, sounds, languages, compiling and copying to the console): [docs/GAME_DATA.md](docs/GAME_DATA.md).

```text
set XBOX_XDK_ROOT=C:\path\to\xdk\5849\sdk\XDK\xbox
python build_scripts/build_xbox.py
```

The output lands in `bin/xbox/`:

- `iso/` holds `default.xbe`, `OptiCraft_720p.xbe`, `default.tbn` (folder thumbnail) and `data/`. Copy that folder to the console's hard disk.
- `OptiCraft.iso` holds the same content as an Xbox ISO, for xemu.

There are two builds, from the same sources:

| | Test build | Public build |
|---|---|---|
| Preset | `xbox-release` | `xbox-public` |
| Configure/build | `python build_scripts/build_xbox.py` (set `-Dxbox_netlog_host=<your PC's IPv4>` via the script/meson options) | `python build_scripts/build_xbox_public.py` |
| Output | `bin/xbox/` | `bin/xbox-public/` |
| Network log | every log line goes over UDP to that PC; read it live with `python scripts/xbox/tools/escuchar_log.py` (allow Python through the Windows firewall) | none, and `MC_LOG_LEVEL` 0 |
| `XBOX_DEPLOY_DIR` | honoured | ignored |
| Use it for | testing on the console and finding hangs or hitches (`xbox.perf`, `xbox.spike` lines) | the ISO/zip you publish |
| Experimental performance variant | `xbox-release-exp` → `bin/xbox-exp/` | `xbox-public-exp` → `bin/xbox-public-exp/` |

Both enable sound and multiplayer (`XBOX_ENABLE_SOUND`, `XBOX_ENABLE_NETWORK`).

The dashboard title image and save image come from `scripts/xbox/media/` (BMPs made from the game's own textures, packed to XPR by the XDK `bundler.exe` during the build); `logo3.png` there is the port-credit screen of the intro.

Optional cache variables:

| Variable | Meaning |
|----------|---------|
| `XBOX_DEPLOY_DIR` | Copies `OptiCraft.iso` there after every build (for example, an emulator ROM folder). |
| `MC_LOG_LEVEL` | `1` keeps a log in an in-memory ring readable from xemu's gdbstub (and in `T:\debug.log` when the code is built with `XBOX_DISK_LOG=1`; off by default because it cost disk writes during play). |
| `XBOX_NETLOG_HOST` | A PC's IPv4 address. Every log line is also sent over UDP (port 9999) to `scripts/xbox/tools/escuchar_log.py`, so a hang on the console can be followed live. |
| `XBOX_ENABLE_SOUND` | Enables DirectSound audio (on in the preset). |

`xbox-bringup` builds a small hardware/toolchain smoke test instead of the game.

The full write-up (requirements, setup, toolchain internals, every adaptation made to the shared code, debugging and known issues) is in [docs/XBOX_PORT.md](docs/XBOX_PORT.md).

#### How the hybrid toolchain works

The XDK's own compiler is Visual C++ 7.1 (2003), which cannot build C++17. So the build combines two toolchains:

- **Compile:** the Meson Xbox cross file (`scripts/meson/gen_cross.py`) drives compilation for 32-bit x86 with `/arch:SSE` (clang-cl/MSVC-compatible). The Pentium III has SSE but no SSE2. The post-link/XBE/ISO steps are pure Python (`scripts/meson/xbox_postlink.py`).
- **Link:** the XDK's linker links against the modern static CRT (`libcmt`, `libcpmt`, `libucrt`), followed by the XDK libraries.

These pieces make that combination boot:

- `src/xbox/runtime/XboxEntry.cpp` does what the XDK's `xapi0` startup does: TLS setup, the main thread and XAPI init. It also runs the XDK libraries' static initializers, which the modern CRT's tables do not reach.
- `src/xbox/runtime/XboxCrtShim.cpp` implements, on top of XAPI and the kernel, the Win32 imports the modern CRT expects. `XboxImports.txt` generates the import thunks.
- `scripts/xbox/patch_pe_for_imagebld.ps1` marks the PE as an Xbox image and moves the CRT's TLS slot from `fs:[2Ch]` to the XDK's `fs:[04h]`. `imagebld` then produces `default.xbe`.
- The VS2022 CRT is prebuilt for SSE2 and, in a few places, uses it with no CPU check. xemu executes SSE2 anyway, but a real console faults on the first such instruction. Two fixes handle this:
  - `scripts/xbox/patch_sse2_moves.ps1` runs after linking. It rewrites the SSE2 data moves to SSE1 and replaces the one SSE2 conversion with an x87 stub. The build prints any SSE2 it leaves behind.
  - `src/xbox/runtime/XboxP3Math.c` supplies x87 versions of the SSE2-only math routines: `ldexp`, `scalbn`, `ceil`, `floor` and the float formatter's `log10`.

The `scripts/xbox/tools` folder has debugging helpers for xemu's gdbstub and for the network log; see its README.

## Development notes

OptiCraft Heritage contains substantial platform-specific changes compared with the behavior it reproduces. Examples include custom render backends, legacy UI work, low-memory chunk policies, console input layers, asset streaming, platform storage, audio backends, profiling, and console-specific performance tuning.

When changing shared systems, keep the platform abstraction boundary intact and avoid introducing PC-only assumptions into common code. Likewise, console-specific optimizations should remain behind platform policies or dedicated backends whenever possible.

## Third-party software

Third-party libraries are kept under `external/` and retain their respective licenses and notices. Review those licenses independently before redistributing binaries.
