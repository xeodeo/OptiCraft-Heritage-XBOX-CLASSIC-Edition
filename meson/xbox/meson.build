# Original Xbox (XDK) build branch. Port of cmake/xbox.cmake.

fs = import('fs')

xdk_root = get_option('xbox_xdk_root')
if xdk_root == ''
  xdk_root = run_command(py, '-c', 'import os; print(os.environ.get("XBOX_XDK_ROOT",""))', check: true).stdout().strip()
endif
if xdk_root == ''
  # Common local checkout location.
  cand = src_root / '../OptiCraft-Xbox/xdk/xbox'
  if fs.is_dir(cand)
    xdk_root = cand
  endif
endif
if xdk_root == '' or not fs.is_dir(xdk_root)
  warning('XBOX_XDK_ROOT not set/found; Xbox build needs the XDK (bin/include/lib).')
endif

bringup = get_option('xbox_bringup')
launcher = get_option('xbox_launcher')
network = get_option('xbox_enable_network')
sound = get_option('xbox_enable_sound')
netlog_host = get_option('xbox_netlog_host')

sel_args = [py, src_root / 'scripts/meson/select_sources.py', '--platform', 'xbox']
if bringup
  sel_args += '--bringup'
endif
if launcher
  sel_args += '--launcher'
endif
sel = run_command(sel_args, check: true).stdout().strip().split('\n')

main_srcs = []
xdk_srcs = []
win32_srcs = []
xboxstrict_srcs = []
foreach line : sel
  if line == ''
    continue
  endif
  parts = line.split('|')
  g = parts[0]
  p = parts[1]
  if g == 'main'
    main_srcs += p
  elif g == 'xdk'
    xdk_srcs += p
  elif g == 'win32'
    win32_srcs += p
  elif g == 'xboxstrict'
    xboxstrict_srcs += p
  endif
endforeach

# Build stamp (regenerated before ninja by the build script; also generated here
# for configure-time completeness).
stamp_cpp = meson.current_build_dir() / 'XboxBuildStamp.cpp'
run_command(py, src_root / 'scripts/meson/xbox_build_stamp.py',
  stamp_cpp, get_option('xbox_version_label'), src_root, check: true)

# Xbox runtime sources (always linked).
imports_asm = meson.current_build_dir() / 'XboxImports.asm'
run_command(py, src_root / 'scripts/meson/gen_xbox_imports.py',
  src_root / 'src/xbox/runtime/XboxImports.txt', imports_asm, check: true)

# MASM-compatible assembler (ml.exe / llvm-ml / uasm / jwasm / wine ml.exe).
masm = disabler()
masm_kind = ''
foreach candidate : [
  ['llvm-ml', 'llvm-ml'],
  ['ml', 'ml'],
  ['uasm', 'uasm'],
  ['jwasm', 'jwasm'],
]
  p = find_program(candidate[0], required: false)
  if p.found()
    masm = p
    masm_kind = candidate[1]
    break
  endif
endforeach
if not masm.found()
  wine = find_program('wine', required: false)
  ml_exe = ''
  if xdk_root != ''
    ml_exe = xdk_root / 'bin/vc71/ml.exe'
  endif
  if wine.found() and ml_exe != '' and fs.exists(ml_exe)
    masm = wine
    masm_kind = 'wine-ml'
  else
    # Last resort: ml.exe on native Windows.
    p = find_program('ml.exe', required: false)
    if p.found()
      masm = p
      masm_kind = 'ml'
    endif
  endif
endif
if not masm.found()
  error('No MASM-compatible assembler found (need llvm-ml, ml, uasm, jwasm, or wine+XDK ml.exe).')
endif

if masm_kind == 'wine-ml'
  ml_exe = xdk_root / 'bin/vc71/ml.exe'
  imports_obj = custom_target('xbox-imports-obj',
    input: imports_asm,
    output: 'XboxImports.obj',
    command: [masm, ml_exe, '/nologo', '/c', '/safeseh', '/Fo@OUTPUT@', '@INPUT@'],
  )
elif masm_kind in ['ml', 'llvm-ml']
  imports_obj = custom_target('xbox-imports-obj',
    input: imports_asm,
    output: 'XboxImports.obj',
    command: [masm, '/nologo', '/c', '/safeseh', '/Fo@OUTPUT@', '@INPUT@'],
  )
else
  # uasm/jwasm: COFF object, -Fo=
  imports_obj = custom_target('xbox-imports-obj',
    input: imports_asm,
    output: 'XboxImports.obj',
    command: [masm, '-q', '-coff', '-c', '-Fo=@OUTPUT@', '@INPUT@'],
  )
endif

runtime_cpp_srcs = [
  src_root / 'src/xbox/runtime/XboxEntry.cpp',
  src_root / 'src/xbox/runtime/XboxCrtShim.cpp',
  stamp_cpp,
]

# Resolve toolchain roots (from cross-file properties, then options/env).
msvc_root = meson.get_external_property('xbox_msvc_root', '')
winsdk_root = meson.get_external_property('xbox_winsdk_root', '')
winsdk_ver = meson.get_external_property('xbox_winsdk_version', '')

stl_includes = []
win32_includes = []
if msvc_root != ''
  stl_includes += ['-I' + msvc_root / 'include']
endif
if winsdk_root != '' and winsdk_ver != ''
  stl_includes += ['-I' + winsdk_root / 'Include' / winsdk_ver / 'ucrt']
  win32_includes += [
    '-I' + winsdk_root / 'Include' / winsdk_ver / 'um',
    '-I' + winsdk_root / 'Include' / winsdk_ver / 'shared',
  ]
endif

xdk_include = []
if xdk_root != ''
  xdk_include = ['-I' + xdk_root / 'include']
endif

common_inc = [
  '-I' + src_root / 'src',
  '-I' + src_root / 'src/pc',
  '-I' + src_root / 'src/xbox',
  '-I' + src_root / 'src/net/minecraft/src',
  '-I' + src_root / 'src/mods',
  '-I' + src_root / 'external/stb',
  '-I' + src_root / 'external/zlib',
  '-I' + src_root / 'external/zlib/contrib/minizip',
  '-I' + src_root / 'meson/config',
  '-I' + src_root / 'external/mbedtls/include',
  '-I' + meson.current_build_dir() / 'zlib',
] + stl_includes

autopilot_v = '0'
if get_option('xbox_autopilot')
  autopilot_v = '1'
endif
async_v = '0'
if get_option('xbox_async_chunk_io')
  async_v = '1'
endif
native17_v = '0'
if get_option('opticraft_native17')
  native17_v = '1'
endif
defines = [
  '-D_XBOX',
  '-DXBOX_PLATFORM',
  '-DNDEBUG',
  '-DNOMINMAX',
  '-D_CRT_SECURE_NO_WARNINGS',
  '-DOPTICRAFT_NATIVE17=' + native17_v,
  '-DMC_LOG_LEVEL=' + get_option('mc_log_level'),
  '-DXBOX_AUTOPILOT=' + autopilot_v,
  '-DXBOX_ASYNC_CHUNK_IO=' + async_v,
  '-D_M_FP_FAST',
  '-D_USE_STD_VECTOR_ALGORITHMS=0',
  '-DMBEDTLS_CONFIG_FILE="mbedtls_config_console.h"',
  '-DOPTICRAFT_MSA_CLIENT_ID="' + get_option('opticraft_msa_client_id') + '"',
]
if not network
  defines += '-DNO_NETWORK'
endif
if network
  defines += '-DPLATFORM_CONSOLE_TLS=1'
endif
if not sound
  defines += '-DNO_SOUND'
endif
if netlog_host != ''
  defines += '-DXBOX_NETLOG_HOST="' + netlog_host + '"'
  netlog_port = get_option('xbox_netlog_port')
  if netlog_port != ''
    defines += '-DXBOX_NETLOG_PORT=' + netlog_port
  endif
endif

# clang-cl / MSVC style flags. Kept as compiler args (cross file also sets base).
c_compile_args = ['/nologo', '/arch:SSE', '/O2', '/GS-', '/Gy', '/Gw', '/utf-8', '/wd4996'] + defines
cpp_compile_args = c_compile_args + ['/EHsc', '/GR', '/Zc:__cplusplus']
# /d2FH4- is MSVC-only; clang-cl ignores unknown /d2 args with a warning in some versions.
if cc.get_id() == 'msvc'
  cpp_compile_args += '/d2FH4-'
endif

# zconf.h generated for the bundled zlib.
zlib_conf = configuration_data()
zlib_conf.set('Z_HAVE_UNISTD_H', 0)
configure_file(input: '../../external/zlib/zconf.h.cmakein',
  output: 'zconf.h',
  configuration: zlib_conf,
  format: 'cmake',
  install: false)
# ensure generated zconf.h is on include path (build dir / zlib)
zconf_inc = ['-I' + meson.current_build_dir()]

# Per-group static libs (preserve per-source include ordering / flags).
xdk_lib = static_library('xbox_xdk', xdk_srcs,
  c_args: c_compile_args + common_inc + zconf_inc + xdk_include,
  cpp_args: cpp_compile_args + common_inc + zconf_inc + xdk_include,
  pic: false)

win32_lib = static_library('xbox_win32', win32_srcs,
  c_args: c_compile_args + common_inc + zconf_inc + win32_includes,
  cpp_args: cpp_compile_args + common_inc + zconf_inc + win32_includes,
  pic: false)

strict_lib = static_library('xbox_strict', xboxstrict_srcs,
  c_args: c_compile_args + common_inc + zconf_inc + win32_includes + ['/fp:strict', '-D_CRT_DECLARE_NONSTDC_NAMES=0'],
  cpp_args: cpp_compile_args + common_inc + zconf_inc + win32_includes + ['/fp:strict', '-D_CRT_DECLARE_NONSTDC_NAMES=0'],
  pic: false)

runtime_lib = static_library('xbox_runtime', runtime_cpp_srcs,
  c_args: c_compile_args + common_inc + zconf_inc + win32_includes,
  cpp_args: cpp_compile_args + common_inc + zconf_inc + win32_includes,
  pic: false)

# XboxP3Math.c must be compiled with /arch:IA32 (no SSE2).
p3_lib = static_library('xbox_p3math', [src_root / 'src/xbox/runtime/XboxP3Math.c'],
  c_args: ['/nologo', '/arch:IA32', '/O2', '/GS-', '/Gy', '/Gw', '/utf-8', '/wd4996'] + defines + common_inc + zconf_inc + win32_includes,
  pic: false)

# Link libraries (order matters: modern CRT first, then XAPI/XDK, xboxkrnl last).
xdk_lib_dir = ''
if xdk_root != ''
  xdk_lib_dir = xdk_root / 'lib'
endif
msvc_lib_dir = meson.get_external_property('xbox_msvc_lib_dir', '')
ucrt_lib_dir = meson.get_external_property('xbox_ucrt_lib_dir', '')

link_args = [
  '/nologo',
  '/FIXED:NO',
  '/SUBSYSTEM:WINDOWS',
  '/NODEFAULTLIB',
  '/ENTRY:XboxEntry',
  '/INCREMENTAL:NO',
  '/OPT:REF',
  '/OPT:ICF',
  '/MAP:' + meson.current_build_dir() / 'OptiCraft.exe.map',
]
if msvc_lib_dir != ''
  link_args += msvc_lib_dir / 'libcmt.lib'
  link_args += msvc_lib_dir / 'libcpmt.lib'
  link_args += msvc_lib_dir / 'libvcruntime.lib'
endif
if ucrt_lib_dir != ''
  link_args += ucrt_lib_dir / 'libucrt.lib'
endif
if msvc_lib_dir != ''
  link_args += msvc_lib_dir / 'legacy_stdio_definitions.lib'
  link_args += msvc_lib_dir / 'legacy_stdio_wide_specifiers.lib'
  link_args += msvc_lib_dir / 'oldnames.lib'
endif
if xdk_lib_dir != ''
  link_args += xdk_lib_dir / 'xapilib.lib'
  link_args += xdk_lib_dir / 'd3d8.lib'
  link_args += xdk_lib_dir / 'd3dx8.lib'
  link_args += xdk_lib_dir / 'xgraphics.lib'
  link_args += xdk_lib_dir / 'dsound.lib'
endif
if (netlog_host != '' or network) and xdk_lib_dir != ''
  link_args += xdk_lib_dir / 'xnet.lib'
endif
if xdk_lib_dir != ''
  link_args += xdk_lib_dir / 'xboxkrnl.lib'
endif

opticraft_exe = executable('OptiCraft', [],
  objects: [
    xdk_lib.extract_all_objects(recursive: false),
    win32_lib.extract_all_objects(recursive: false),
    strict_lib.extract_all_objects(recursive: false),
    runtime_lib.extract_all_objects(recursive: false),
    p3_lib.extract_all_objects(recursive: false),
    imports_obj,
  ],
  link_args: link_args,
  name_suffix: 'exe',
  build_by_default: true,
)

bin_subdir = get_option('xbox_bin_subdir')
if get_option('xbox_autopilot')
  bin_subdir = 'xbox-autotest'
endif
bin_dir = src_root / 'bin' / bin_subdir
iso_dir = bin_dir / 'iso'

# Tool commands (semicolon-separated). Cross file can set these for wine/etc.
def_tool = lambda name, fallback: meson.get_external_property(name, fallback)
imagebld_default = ''
if xdk_root != ''
  imagebld_default = xdk_root / 'bin/imagebld.exe'
endif
imagebld_cmd = def_tool('xbox_imagebld', imagebld_default)
bundler_default = ''
if xdk_root != ''
  bundler_default = xdk_root / 'bin/bundler.exe'
endif
bundler_cmd = def_tool('xbox_bundler', bundler_default)
extract_xiso_cmd = def_tool('xbox_extract_xiso', '')

# If not provided, try to find extract-xiso on PATH.
if extract_xiso_cmd == ''
  ex = find_program('extract-xiso', required: false)
  if ex.found()
    extract_xiso_cmd = ex.full_path()
  endif
endif

limit_mem_flag = []
if get_option('xbox_limit_memory')
  limit_mem_flag = ['--limit-memory']
endif
launcher_flag = []
if launcher
  launcher_flag = ['--launcher']
endif
autopilot_flag = []
if get_option('xbox_autopilot')
  autopilot_flag = ['--autopilot']
endif
async_flag = []
if get_option('xbox_async_chunk_io')
  async_flag = ['--async-chunk-io']
endif

postlink = custom_target('xbox-postlink',
  input: opticraft_exe,
  output: 'xbox-postlink.stamp',
  command: [
    py, src_root / 'scripts/meson/xbox_postlink.py',
    '--exe', '@INPUT@',
    '--map', meson.current_build_dir() / 'OptiCraft.exe.map',
    '--src-root', src_root,
    '--bin-dir', bin_dir,
    '--iso-dir', iso_dir,
    '--xdk-root', xdk_root,
    '--data-dir', get_option('xbox_data_dir'),
    '--assets-pak', get_option('xbox_assets_pak'),
    '--bundler', bundler_cmd,
    '--imagebld', imagebld_cmd,
    '--extract-xiso', extract_xiso_cmd,
    '--title-name', get_option('xbox_title_name'),
    '--title-id', get_option('xbox_title_id'),
    '--stack-size', get_option('xbox_stack_size'),
    limit_mem_flag,
    launcher_flag,
    autopilot_flag,
    async_flag,
    '--deploy-dir', get_option('xbox_deploy_dir'),
    '--stamp', '@OUTPUT@',
  ],
  build_by_default: true,
)

xbox_data = custom_target('xbox-data.stamp',
  output: 'xbox-data.stamp',
  command: [
    py, src_root / 'scripts/meson/xbox_stage_data.py',
    '--src-root', src_root,
    '--iso-dir', iso_dir,
    '--data-dir', get_option('xbox_data_dir'),
    '--assets-pak', get_option('xbox_assets_pak'),
    '--stamp', '@OUTPUT@',
  ],
  build_by_default: false,
)
alias_target('xbox-data', xbox_data)
