# PlayStation 2 (EE) build branch. Port of cmake/ps2.cmake.

fs = import('fs')

ps2dev = get_option('ps2dev_root')
if ps2dev == ''
  ps2dev = run_command(py, '-c', 'import os; print(os.environ.get("PS2DEV",""))', check: true).stdout().strip()
endif
if ps2dev == ''
  ps2dev = '/usr/local/ps2dev'
endif
ps2sdk = run_command(py, '-c', 'import os,sys; print(os.environ.get("PS2SDK", sys.argv[1] + "/ps2sdk"))', ps2dev, check: true).stdout().strip()

net = get_option('ps2_enable_network')
remote_debug = get_option('ps2_remote_debug')
sound = get_option('ps2_enable_sound')

sel_args = [py, src_root / 'scripts/meson/select_sources.py', '--platform', 'ps2']
if net
  sel_args += '--network'
endif
if remote_debug
  sel_args += '--remote-debug'
endif
sel = run_command(sel_args, check: true).stdout().strip().split('\n')

main_srcs = []
strict_srcs = []
minizip_srcs = []
usbdrv_srcs = []
errno_srcs = []
foreach line : sel
  if line == ''
    continue
  endif
  parts = line.split('|')
  g = parts[0]
  p = parts[1]
  if g == 'main'
    main_srcs += p
  elif g == 'strict'
    strict_srcs += p
  elif g == 'minizip'
    minizip_srcs += p
  elif g == 'usbdrv'
    usbdrv_srcs += p
  elif g == 'errno'
    errno_srcs += p
  endif
endforeach

# VU microprograms (dvp-as emits .o for meson to link; .vo is dropped).
dvp_as = find_program('dvp-as', dirs: [ps2dev / 'dvp/bin', ps2dev / 'bin'], required: false)
vu_sources = []
vu1_active = false
if get_option('ps2_enable_vu1_terrain')
  if dvp_as.found()
    vu1_o = custom_target('ps2-vu1-terrain',
      input: src_root / 'src/ps2/vu1/Ps2Vu1Terrain.vsm',
      output: 'Ps2Vu1Terrain.o',
      command: [dvp_as, '-o', '@OUTPUT@', '@INPUT@'],
    )
    vu_sources += vu1_o
    vu1_active = true
  else
    warning('PS2_ENABLE_VU1_TERRAIN requested but dvp-as was not found; using the native VU0 fallback')
  endif
endif

vu0_active = false
if get_option('ps2_enable_vu0_mesh_finalize')
  if dvp_as.found()
    vu0_o = custom_target('ps2-vu0-mesh-finalize',
      input: src_root / 'src/ps2/vu0/Ps2Vu0MeshFinalize.vsm',
      output: 'Ps2Vu0MeshFinalize.o',
      command: [dvp_as, '-o', '@OUTPUT@', '@INPUT@'],
    )
    vu_sources += vu0_o
    vu0_active = true
  else
    warning('PS2_ENABLE_VU0_MESH_FINALIZE requested but dvp-as was not found; using CPU mesh packing')
  endif
endif

irx_dir = ps2sdk / 'iop/irx'
irx_names = ['usbd', 'bdm', 'bdmfs_fatfs', 'usbmass_bd', 'iomanX', 'fileXio']
irx_files = []
foreach n : irx_names
  f = irx_dir / (n + '.irx')
  if not fs.exists(f)
    error('Ps2UsbDrivers needs ' + f)
  endif
  irx_files += f
endforeach
irx_hash = run_command(py, src_root / 'scripts/meson/hash_files.py', irx_files, check: true).stdout().strip()

opt_level = get_option('mc_log_level')
sync_writes = get_option('mc_log_sync_writes')
commit_every = get_option('mc_log_commit_every')
netlog_host = get_option('ps2_netlog_host')
static_ip = get_option('ps2_static_ip')
static_mask = get_option('ps2_static_mask')
static_gateway = get_option('ps2_static_gateway')
static_dns = get_option('ps2_static_dns')

effective_log = opt_level
if netlog_host != '' and effective_log.to_int() < 1
  message('PS2 netlog: bumping effective MC_LOG_LEVEL from ' + effective_log + ' to 1')
  effective_log = '1'
endif

if netlog_host != '' and not net
  error('ps2_netlog_host requires ps2_enable_network=true')
endif
if static_ip != '' and not net
  error('ps2_static_ip requires ps2_enable_network=true')
endif
if get_option('ps2_optimization_validation') and effective_log.to_int() < 1
  warning('PS2_OPTIMIZATION_VALIDATION needs mc_log_level >= 1 to emit summaries')
endif
if remote_debug and get_option('buildtype') == 'release'
  error('ps2_remote_debug requires a symbol-preserving build type; use a debug/debugoptimized build')
endif

native17_v = '0'
if get_option('opticraft_native17')
  native17_v = '1'
endif
defines = [
  '-D_EE',
  '-DPS2_PLATFORM',
  '-DNO_EGL',
  '-DOPTICRAFT_NATIVE17=' + native17_v,
  '-DMC_LOG_LEVEL=' + effective_log,
  '-DOPTICRAFT_MSA_CLIENT_ID="' + get_option('opticraft_msa_client_id') + '"',
]
if not net
  defines += '-DNO_NETWORK'
else
  defines += '-DPS2_ENABLE_NETWORK=1'
endif
tls = net and not remote_debug
if tls
  defines += ['-DPLATFORM_CONSOLE_TLS=1', '-DMBEDTLS_CONFIG_FILE="mbedtls_config_console.h"']
endif
if get_option('ps2_ntsc_mode')
  defines += '-DPS2_NTSC_MODE'
endif
if vu1_active
  defines += '-DPS2_ENABLE_VU1_TERRAIN'
endif
if vu0_active
  defines += '-DPS2_ENABLE_VU0_MESH_FINALIZE'
endif
if get_option('ps2_enable_perspective_textures')
  defines += '-DPS2_ENABLE_PERSPECTIVE_TEXTURES'
endif
if get_option('ps2_enable_psmt8')
  defines += '-DPS2_ENABLE_PSMT8'
endif
if get_option('ps2_render_stats')
  defines += '-DPS2_RENDER_STATS'
endif
if get_option('ps2_optimization_validation')
  defines += '-DPS2_OPTIMIZATION_VALIDATION'
endif
if get_option('ps2_merge_water_tops')
  defines += '-DPS2_MERGE_WATER_TOPS'
endif
if remote_debug
  defines += '-DPS2_REMOTE_DEBUG'
endif
if sync_writes != ''
  defines += '-DMC_LOG_SYNC_WRITES=' + sync_writes
endif
if commit_every != ''
  defines += '-DMC_LOG_COMMIT_EVERY=' + commit_every
endif
if not sound
  defines += '-DNO_SOUND'
endif
if netlog_host != ''
  defines += '-DPS2_NETLOG_HOST="' + netlog_host + '"'
endif
if net and not remote_debug
  defines += '-DPS2_WRAP_NETMAN=1'
endif
if static_ip != '' and static_gateway != ''
  defines += [
    '-DPS2_STATIC_IP_BYTES=' + static_ip.replace('.', ','),
    '-DPS2_STATIC_MASK_BYTES=' + static_mask.replace('.', ','),
    '-DPS2_STATIC_GATEWAY_BYTES=' + static_gateway.replace('.', ','),
  ]
  if static_dns != ''
    defines += '-DPS2_STATIC_DNS_BYTES=' + static_dns.replace('.', ',')
  endif
  message('PS2 static IP: ' + static_ip + '/' + static_mask + ' gw=' + static_gateway + ' (DHCP off)')
endif

buildtype = get_option('buildtype')
if buildtype in ['debugoptimized', 'release', 'minsize']
  defines += '-DNDEBUG'
endif

c_args = ['-mno-check-zero-division', '-fno-math-errno', '-fno-trapping-math',
  'SHELL:--param l1-cache-size=8', 'SHELL:--param l1-cache-line-size=64', 'SHELL:--param l2-cache-size=0']
cxx_args = c_args
if buildtype in ['release', 'minsize']
  c_args += ['-O2', '-fno-ident', '-fno-asynchronous-unwind-tables', '-ffunction-sections', '-fdata-sections']
  cxx_args += ['-O2', '-fno-ident', '-fno-asynchronous-unwind-tables', '-ffunction-sections', '-fdata-sections']
endif
if remote_debug
  c_args += ['-O2', '-g']
  cxx_args += ['-O2', '-g']
endif

inc = include_directories(
  '../../src', '../../src/pc', '../../src/ps2',
  '../../src/net/minecraft/src', '../../src/mods',
  '../../external/stb', '../../external/miniaudio',
  '../../external/zlib/contrib/minizip',
  '../../meson/config', '../../external/mbedtls/include',
)
ps2_inc_args = [
  '-I' + src_root / 'src',
  '-I' + src_root / 'src/pc',
  '-I' + src_root / 'src/ps2',
  '-I' + src_root / 'src/net/minecraft/src',
  '-I' + src_root / 'src/mods',
  '-I' + src_root / 'external/stb',
  '-I' + src_root / 'external/miniaudio',
  '-I' + src_root / 'external/zlib/contrib/minizip',
  '-I' + src_root / 'meson/config',
  '-I' + src_root / 'external/mbedtls/include',
  '-I' + ps2sdk / 'ee/include',
  '-I' + ps2sdk / 'common/include',
  '-I' + ps2sdk / 'ports/include',
  '-I' + ps2dev / 'gsKit/include',
]

main_c = c_args + defines + ps2_inc_args
main_cxx = cxx_args + defines + ps2_inc_args

main_lib = static_library('ps2_main', main_srcs,
  c_args: main_c, cpp_args: main_cxx, pic: false)

strict_extra = []
if cc.get_id() in ['gcc', 'clang']
  strict_extra = ['-ffp-contract=off']
endif
strict_lib = static_library('ps2_strict', strict_srcs,
  c_args: main_c + strict_extra,
  cpp_args: main_cxx + strict_extra,
  pic: false)

minizip_lib = static_library('ps2_minizip', minizip_srcs,
  c_args: main_c + ['-DUSE_FILE32API'],
  cpp_args: main_cxx + ['-DUSE_FILE32API'],
  pic: false)

extra_objs = []
extra_link_whole = [main_lib, strict_lib, minizip_lib]

if usbdrv_srcs.length() > 0
  usbdrv_lib = static_library('ps2_usbdrv', usbdrv_srcs,
    c_args: main_c + ['-DPS2_IRX_DIR="' + irx_dir + '"', '-DPS2_IRX_DEPS=' + irx_hash],
    cpp_args: main_cxx + ['-DPS2_IRX_DIR="' + irx_dir + '"', '-DPS2_IRX_DEPS=' + irx_hash],
    pic: false)
  extra_link_whole += usbdrv_lib
endif

if errno_srcs.length() > 0
  errno_lib = static_library('ps2_errno', errno_srcs,
    c_args: main_c + ['-fno-lto'],
    pic: false)
  extra_link_whole += errno_lib
endif

extra_objs += vu_sources

# Linker script selection (release uses exception-safe copy when --gc-sections active).
linkfile_release = '0'
if buildtype in ['release', 'minsize']
  linkfile_release = '1'
endif
linkfile = run_command(py, src_root / 'scripts/meson/ps2_linkfile.py',
  ps2sdk, meson.current_build_dir(), linkfile_release,
  check: true).stdout().strip()

link_args = [
  '-T' + linkfile,
  '-Wl,-Map,' + meson.current_build_dir() / 'OptiCraft.map',
  '-flto=1',
  '-flto-partition=none',
]
if buildtype in ['release', 'minsize']
  link_args += ['-s', '-Wl,-zmax-page-size=128', '-Wl,--gc-sections']
endif

# --wrap for IOP lock and (optionally) netman/ip4_input.
wraps = [
  'fioOpen','fioClose','fioRead','fioWrite','fioLseek','fioIoctl','fioDopen','fioDclose',
  'fioDread','fioGetstat','fioRemove','fioMkdir','fioRmdir',
  'audsrv_play_audio','audsrv_available','audsrv_queued','audsrv_set_format',
  'audsrv_stop_audio','audsrv_set_volume','audsrv_load_adpcm','audsrv_ch_play_adpcm',
  'audsrv_adpcm_set_volume_and_pan','audsrv_free_adpcm','audsrv_is_adpcm_playing',
  'ps2ipc_socket','ps2ipc_bind','ps2ipc_connect','ps2ipc_disconnect','ps2ipc_recv',
  'ps2ipc_recvfrom','ps2ipc_send','ps2ipc_sendto','ps2ipc_ioctl','ps2ipc_getsockopt',
  'ps2ipc_setsockopt',
  'mcInit','mcGetInfo','mcOpen','mcClose','mcSeek','mcRead','mcWrite','mcFlush','mcMkDir','mcChdir',
  'mcGetDir','mcSetFileInfo','mcDelete','mcRename','mcGetEntSpace',
  'PS2KbdInit','PS2KbdRead','PS2KbdReadRaw','PS2KbdSetReadmode','PS2KbdSetBlockingMode',
  'PS2KbdFlushBuffer','PS2KbdClose',
  'PS2MouseInit','PS2MouseRead','PS2MouseSetReadMode','PS2MouseEnum','PS2MouseReset',
  'SifExecModuleBuffer','SifLoadStartModule',
]
wrap_netman = net and not remote_debug
if wrap_netman
  wraps += ['NetManRpcNetIFXmit', 'NetManRpcIoctl', 'ip4_input']
endif
foreach w : wraps
  link_args += '-Wl,--wrap=' + w
endforeach
if net
  link_args += '-Wl,--undefined=errno'
endif

libdirs = ['-L' + ps2sdk / 'ee/lib', '-L' + ps2sdk / 'ports/lib', '-L' + ps2dev / 'gsKit/lib']
link_args += libdirs

# Libraries in link order (CMake target_link_libraries).
ps2_libs = ['-lgskit', '-ldmakit', '-ldma', '-lgraph', '-lpatches', '-lpad', '-lmc', '-lvux', '-lkbd', '-lmouse']
if sound
  ps2_libs += '-laudsrv'
endif
ps2_libs += '-lz'
if net and remote_debug
  ps2_libs += '-lps2ips'
elif net
  ps2_libs += ['-lps2ip', '-lnetman']
endif
ps2_libs += ['-lkernel', '-lc']
link_args += ps2_libs

elf = executable('OptiCraft', [],
  objects: extra_objs,
  link_whole: extra_link_whole,
  link_args: link_args,
  name_suffix: 'elf',
  build_by_default: true,
)

out_dir = src_root / get_option('ps2_output_dir')
app_dir = out_dir / 'usb/MCBETA'

# Post-link: validate/strip/stage ELF and package runtime IOP modules.
readelf = find_program('mips64r5900el-ps2-elf-readelf', 'ee-readelf',
  dirs: [ps2dev / 'ee/bin', ps2dev / 'bin'], required: true)
objcopy = find_program('mips64r5900el-ps2-elf-objcopy', 'ee-objcopy',
  dirs: [ps2dev / 'ee/bin', ps2dev / 'bin'], required: buildtype in ['release', 'minsize'])
objcopy_path = ''
if objcopy.found()
  objcopy_path = objcopy.full_path()
endif

stage_irx = []
if sound
  stage_irx += ['--stage-irx', 'audsrv']
endif
if net
  if remote_debug
    stage_irx += ['--stage-irx', 'ps2ips']
  else
    foreach n : ['ps2dev9', 'netman', 'smap']
      stage_irx += ['--stage-irx', n]
    endforeach
  endif
endif
foreach n : ['usbd', 'ps2kbd', 'ps2mouse']
  stage_irx += ['--stage-irx', n]
endforeach

strip_flag = []
if buildtype in ['release', 'minsize']
  strip_flag = ['--strip']
endif

postlink = custom_target('ps2-postlink',
  input: elf,
  output: 'ps2-postlink.stamp',
  command: [
    py, src_root / 'scripts/meson/ps2_postlink.py',
    '--readelf', readelf.full_path(),
    '--objcopy', objcopy_path,
    '--elf', '@INPUT@',
    '--linked-report', meson.current_build_dir() / 'OptiCraft.linked-size.txt',
    '--packaged-report', meson.current_build_dir() / 'OptiCraft.size.txt',
    strip_flag,
    '--outdir', out_dir,
    '--appdir', app_dir,
    '--irxdir', irx_dir,
    stage_irx,
    '--stamp', '@OUTPUT@',
  ],
  build_by_default: true,
)

# Staging data/ is slow; run on demand: ninja -C <build> ps2-data.stamp
ps2_data = custom_target('ps2-data.stamp',
  output: 'ps2-data.stamp',
  command: [py, src_root / 'scripts/meson/ps2_stage_data.py', src_root, app_dir, '@OUTPUT@'],
  build_by_default: false,
)
alias_target('ps2-data', ps2_data)
