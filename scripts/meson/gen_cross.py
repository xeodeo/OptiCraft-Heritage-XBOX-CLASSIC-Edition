#!/usr/bin/env python3
"""Generate Meson cross files for PS2/Wii/Xbox.

Supports:
- PS2: devkitPS2/ps2dev GCC toolchain (native layout, Linux/Windows)
- Wii: devkitPPC toolchain
- Xbox: native Windows (XDK+MSVC/clang-cl) and Linux/macOS (clang-cl + lld-link + wine for XDK tools)
"""
import argparse
import os
import shlex
import shutil
import subprocess
import sys
from pathlib import Path


def which(name):
    return shutil.which(name) or ''


def win_short(path):
    if os.name != 'nt' or not path or not os.path.exists(path):
        return path
    try:
        r = subprocess.run(
            ['powershell', '-NoProfile', '-NonInteractive', '-Command',
             "(New-Object -ComObject Scripting.FileSystemObject).GetFolder($env:_P).ShortPath"],
            capture_output=True, text=True,
            env={**os.environ, '_P': path})
        s = r.stdout.strip()
        if r.returncode == 0 and s:
            return s.replace('\\', '/')
    except Exception:
        pass
    return path


def find_vswhere():
    p = os.environ.get('ProgramFiles(x86)', '') + r'\Microsoft Visual Studio\Installer\vswhere.exe'
    return p if os.path.exists(p) else which('vswhere')


def detect_msvc():
    vswhere = find_vswhere()
    if not vswhere:
        return '', ''
    r = subprocess.run([vswhere, '-latest', '-products', '*',
                        '-requires', 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64',
                        '-property', 'installationPath'], capture_output=True, text=True)
    vs = r.stdout.strip()
    if not vs:
        return '', ''
    ver_file = Path(vs) / 'VC/Auxiliary/Build/Microsoft.VCToolsVersion.default.txt'
    if not ver_file.exists():
        return '', ''
    ver = ver_file.read_text().strip()
    root = str(Path(vs) / 'VC/Tools/MSVC' / ver)
    return root, vs


def detect_winsdk():
    root = os.environ.get('WindowsSdkDir', '')
    ver = os.environ.get('WindowsSDKVersion', '').strip('\\')
    if not root:
        root = os.environ.get('ProgramFiles(x86)', '') + r'\Windows Kits\10'
    if not ver:
        inc = Path(root) / 'Include'
        if inc.is_dir():
            versions = sorted([p.name for p in inc.iterdir() if p.name.startswith('10.')])
            ver = versions[-1] if versions else ''
    return root.replace('\\', '/'), ver


def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w', newline='\n') as fh:
        fh.write(text)
    print('wrote ' + path)


def gen_ps2(args):
    ps2dev = args.ps2dev or os.environ.get('PS2DEV', '/usr/local/ps2dev')
    ps2sdk = args.ps2sdk or os.environ.get('PS2SDK', os.path.join(ps2dev, 'ps2sdk'))
    if os.name == 'nt':
        ps2dev = win_short(ps2dev)
        ps2sdk = win_short(ps2sdk)
    prefix = os.path.join(ps2dev, 'ee', 'bin')
    # ps2dev.cmake sets EE_CFLAGS/EE_LDFLAGS; we mirror the important base flags.
    # The toolchain's ps2dev.cmake is the source of truth for SDK layout, but the
    # actual compile flags we need are stable: EE MIPS R5900, ABI eabi, etc.
    # We read them from environment if the toolchain was sourced? No. Use the
    # canonical flags.
    common = ['-D_EE', '-G0', '-Wall', '-Wno-unused', '-Wno-strict-aliasing',
              '-fno-common', '-fno-strict-aliasing',
              '-I' + ps2sdk + '/ee/include',
              '-I' + ps2sdk + '/common/include',
              '-I' + ps2sdk + '/ports/include',
              '-I' + ps2dev + '/gsKit/include']
    c = os.path.join(prefix, 'mips64r5900el-ps2-elf-gcc')
    cxx = os.path.join(prefix, 'mips64r5900el-ps2-elf-g++')
    ar = os.path.join(prefix, 'mips64r5900el-ps2-elf-ar')
    strip = os.path.join(prefix, 'mips64r5900el-ps2-elf-strip')
    ld = os.path.join(prefix, 'mips64r5900el-ps2-elf-gcc')
    write(args.out, f"""[binaries]
c = '{c}'
cpp = '{cxx}'
ar = '{ar}'
strip = '{strip}'
c_ld = '{ld}'
cpp_ld = '{ld}'

[built-in options]
c_args = {common!r}
cpp_args = {common!r}
c_link_args = []
cpp_link_args = []

[host_machine]
system = 'ps2'
cpu_family = 'mips64'
cpu = 'mips64r5900el'
endian = 'little'

[properties]
needs_exe_wrapper = true
ps2dev = '{ps2dev}'
ps2sdk = '{ps2sdk}'
""")


def gen_wii(args):
    dkp = args.devkitpro or os.environ.get('DEVKITPRO', '/opt/devkitpro')
    dkp = dkp.replace('\\', '/')
    devkitppc = dkp + '/devkitPPC'
    libogc = dkp + '/libogc'
    wii_portlibs = dkp + '/portlibs/wii'
    ppc_portlibs = dkp + '/portlibs/ppc'
    exe = '.exe' if os.name == 'nt' and os.path.exists(devkitppc + '/bin/powerpc-eabi-gcc.exe') else ''
    prefix = devkitppc + '/bin/powerpc-eabi-'
    machdep = ['-DHW_RVL', '-mrvl', '-mcpu=750', '-meabi', '-mhard-float']
    write(args.out, f"""[binaries]
c = '{prefix}gcc{exe}'
cpp = '{prefix}g++{exe}'
ar = '{prefix}ar{exe}'
strip = '{prefix}strip{exe}'
pkg-config = 'pkg-config'

[built-in options]
c_args = {machdep!r}
cpp_args = {machdep!r}
c_link_args = {machdep!r}
cpp_link_args = {machdep!r}

[host_machine]
system = 'wii'
cpu_family = 'ppc'
cpu = 'powerpc750'
endian = 'big'

[properties]
needs_exe_wrapper = true
devkitpro = '{dkp}'
devkitppc = '{devkitppc}'
libogc = '{libogc}'
wii_portlibs = '{wii_portlibs}'
ppc_portlibs = '{ppc_portlibs}'
""")


def gen_xbox(args):
    xdk = args.xdk_root or os.environ.get('XBOX_XDK_ROOT', '')
    xdk = xdk.replace('\\', '/')
    msvc_root, _ = detect_msvc()
    winsdk_root, winsdk_ver = detect_winsdk()
    if args.msvc_root:
        msvc_root = args.msvc_root.replace('\\', '/')
    if args.winsdk_root:
        winsdk_root = args.winsdk_root.replace('\\', '/')
    if args.winsdk_version:
        winsdk_ver = args.winsdk_version

    use_wine = (os.name != 'nt')
    # Compiler: prefer clang-cl. On Windows it may be on PATH; on Linux too.
    clang_cl = which('clang-cl') or 'clang-cl'
    lld_link = which('lld-link') or 'lld-link'

    if os.name == 'nt':
        # Native Windows: clang-cl + lld-link (or XDK link.exe if requested).
        linker = lld_link
        imagebld = f'{xdk}/bin/imagebld.exe'
        bundler = f'{xdk}/bin/bundler.exe'
        linker_prop = linker
        imagebld_prop = imagebld
        bundler_prop = bundler
    else:
        # Cross from Linux/macOS: clang-cl + lld-link for compile/link, wine for XDK tools.
        linker = lld_link
        linker_prop = linker
        imagebld_prop = f'wine;{xdk}/bin/imagebld.exe'
        bundler_prop = f'wine;{xdk}/bin/bundler.exe'

    msvc_lib = (msvc_root + '/lib/x86') if msvc_root else ''
    ucrt_lib = (winsdk_root + '/Lib/' + winsdk_ver + '/ucrt/x86') if (winsdk_root and winsdk_ver) else ''

    # c_args keep it minimal; xbox meson.build adds the real /arch /O2 etc.
    write(args.out, f"""[binaries]
c = '{clang_cl}'
cpp = '{clang_cl}'
c_ld = '{linker_prop}'
cpp_ld = '{linker_prop}'
ar = '{which('llvm-lib') or 'llvm-lib'}'
strip = 'true'

[built-in options]
c_args = ['-m32']
cpp_args = ['-m32']
c_link_args = ['/MACHINE:X86']
cpp_link_args = ['/MACHINE:X86']
b_vscrt = 'static_from_buildtype'

[properties]
needs_exe_wrapper = true
xbox_xdk_root = '{xdk}'
xbox_msvc_root = '{msvc_root}'
xbox_winsdk_root = '{winsdk_root}'
xbox_winsdk_version = '{winsdk_ver}'
xbox_msvc_lib_dir = '{msvc_lib}'
xbox_ucrt_lib_dir = '{ucrt_lib}'
xbox_imagebld = '{imagebld_prop}'
xbox_bundler = '{bundler_prop}'

[host_machine]
system = 'windows'
cpu_family = 'x86'
cpu = 'i686'
endian = 'little'
""")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--target', required=True, choices=['ps2', 'wii', 'xbox'])
    ap.add_argument('--out', required=True)
    ap.add_argument('--ps2dev')
    ap.add_argument('--ps2sdk')
    ap.add_argument('--devkitpro')
    ap.add_argument('--xdk-root')
    ap.add_argument('--msvc-root')
    ap.add_argument('--winsdk-root')
    ap.add_argument('--winsdk-version')
    args = ap.parse_args()
    if args.target == 'ps2':
        gen_ps2(args)
    elif args.target == 'wii':
        gen_wii(args)
    else:
        gen_xbox(args)


if __name__ == '__main__':
    main()
