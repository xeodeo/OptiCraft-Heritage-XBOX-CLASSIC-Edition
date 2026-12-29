# Nintendo Wii (devkitPPC/libogc) build branch. Port of cmake/wii.cmake.

fs = import('fs')

devkitpro = run_command(py, '-c', 'import os; print(os.environ.get("DEVKITPRO",""))', check: true).stdout().strip()
if devkitpro == ''
  foreach cand : ['/opt/devkitpro', 'C:/devkitPro']
    if fs.is_dir(cand / 'devkitPPC')
      devkitpro = cand
      break
    endif
  endforeach
endif
if devkitpro == '' or not fs.is_dir(devkitpro / 'devkitPPC')
  error('devkitPro not found. Set DEVKITPRO or install devkitPPC/libogc.')
endif

devkitppc = devkitpro / 'devkitPPC'
libogc = devkitpro / 'libogc'
wii_portlibs = devkitpro / 'portlibs/wii'
ppc_portlibs = devkitpro / 'portlibs/ppc'

bringup = get_option('wii_bringup')
network = get_option('wii_enable_network')
sound = get_option('wii_enable_sound')

wii_log = get_option('wii_log_level')
log_level = get_option('mc_log_level')
if wii_log != ''
  log_level = wii_log
endif

sel_args = [py, src_root / 'scripts/meson/select_sources.py', '--platform', 'wii']
if bringup
  sel_args += '--bringup'
endif
if network
  sel_args += '--network'
endif
sel = run_command(sel_args, check: true).stdout().strip().split('\n')

main_srcs = []
strict_srcs = []
minizip_srcs = []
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
  endif
endforeach

deflicker_v = '0'
if get_option('wii_deflicker')
  deflicker_v = '1'
endif
rgb5a3_v = '0'
if get_option('wii_texture_rgb5a3')
  rgb5a3_v = '1'
endif
oom_v = '0'
if get_option('wii_oom_error_screen')
  oom_v = '1'
endif
native17_v = '0'
if get_option('opticraft_native17')
  native17_v = '1'
endif
defines = [
  '-DHW_RVL',
  '-DWII_PLATFORM',
  '-DGEKKO',
  '-DOPTICRAFT_NATIVE17=' + native17_v,
  '-DMC_LOG_LEVEL=' + log_level,
  '-DWII_DEFLICKER=' + deflicker_v,
  '-DWII_TEXTURE_RGB5A3=' + rgb5a3_v,
  '-DWII_OOM_ERROR_SCREEN=' + oom_v,
]
if not network
  defines += '-DNO_NETWORK'
else
  defines += '-DWII_ENABLE_NETWORK=1'
endif
if get_option('wii_widescreen')
  defines += '-DWII_WIDESCREEN'
endif
if get_option('wii_console_low')
  defines += '-DPLATFORM_CONSOLE_LOW=1'
endif
if not get_option('wii_bounded_world')
  defines += '-DPLATFORM_BOUNDED_WORLD=0'
endif
if not sound
  defines += '-DNO_SOUND'
endif

buildtype = get_option('buildtype')
if buildtype in ['debugoptimized', 'release', 'minsize']
  defines += '-DNDEBUG'
endif

c_args = ['-fno-math-errno', '-fno-trapping-math']
cxx_args = c_args + ['-frtti']
if buildtype == 'release'
  c_args += '-O2'
  cxx_args += '-O2'
elif buildtype == 'minsize'
  c_args += '-Os'
  cxx_args += '-Os'
endif
if get_option('wii_gc_sections')
  c_args += ['-ffunction-sections', '-fdata-sections']
  cxx_args += ['-ffunction-sections', '-fdata-sections']
endif

inc_args = [
  '-I' + src_root / 'src',
  '-I' + src_root / 'src/pc',
  '-I' + src_root / 'src/wii',
  '-I' + src_root / 'external/stb',
  '-I' + src_root / 'external/zlib/contrib/minizip',
  '-I' + libogc / 'include',
  '-I' + wii_portlibs / 'include',
  '-I' + ppc_portlibs / 'include',
]

main_c = c_args + defines + inc_args
main_cxx = cxx_args + defines + inc_args

libs = []
if minizip_srcs.length() > 0
  minizip_lib = static_library('wii_minizip', minizip_srcs,
    c_args: main_c + ['-DUSE_FILE32API'],
    pic: false)
  libs += minizip_lib
endif
if strict_srcs.length() > 0
  strict_extra = []
  if cc.get_id() in ['gcc', 'clang']
    strict_extra = ['-ffp-contract=off']
  endif
  strict_lib = static_library('wii_strict', strict_srcs,
    c_args: main_c + strict_extra,
    cpp_args: main_cxx + strict_extra,
    pic: false)
  libs += strict_lib
endif

main_lib = static_library('wii_main', main_srcs,
  c_args: main_c, cpp_args: main_cxx, pic: false)
libs += main_lib

link_args = ['-Wl,-Map,' + meson.current_build_dir() / 'OptiCraft.map']
if buildtype in ['release', 'minsize']
  link_args += '-s'
endif
if get_option('wii_gc_sections')
  link_args += '-Wl,--gc-sections'
endif

libdirs = ['-L' + libogc / 'lib/wii', '-L' + wii_portlibs / 'lib', '-L' + ppc_portlibs / 'lib']
link_args += libdirs

wii_link_libs = []
if not bringup
  # zlib comes from the ppc portlibs (package ppc-zlib).
  if not (fs.exists(ppc_portlibs / 'lib/libz.a') or fs.exists(wii_portlibs / 'lib/libz.a'))
    error('Wii build: zlib not found in ' + wii_portlibs / 'lib or ' + ppc_portlibs / 'lib. Install ppc-zlib.')
  endif
  wii_link_libs += '-lz'
  wii_link_libs += '-lwiikeyboard'
endif
wii_link_libs += '-lfat'
if sound
  wii_link_libs += '-lasnd'
endif
wii_link_libs += ['-lwiiuse', '-lbte', '-logc', '-lm']
link_args += wii_link_libs

elf = executable('OptiCraft', [],
  link_whole: libs,
  link_args: link_args,
  name_suffix: 'elf',
  build_by_default: true,
)

out_dir = src_root / 'bin/wii'
sd_root = out_dir / 'sd'
app_dir = sd_root / 'apps/OptiCraft'

readelf = find_program('powerpc-eabi-readelf', dirs: [devkitppc / 'bin'], required: false)
elf2dol = find_program('elf2dol', dirs: [devkitpro / 'tools/bin'], required: false)
readelf_path = ''
if readelf.found()
  readelf_path = readelf.full_path()
endif
elf2dol_path = ''
if elf2dol.found()
  elf2dol_path = elf2dol.full_path()
endif


postlink = custom_target('wii-postlink',
  input: elf,
  output: 'wii-postlink.stamp',
  command: [
    py, src_root / 'scripts/meson/wii_postlink.py',
    '--elf', '@INPUT@',
    '--outdir', out_dir,
    '--appdir', app_dir,
    '--version', meson.project_version(),
    '--readelf', readelf_path,
    '--elf2dol', elf2dol_path,
    '--stamp', '@OUTPUT@',
  ],
  build_by_default: true,
)

wii_data = custom_target('wii-data.stamp',
  output: 'wii-data.stamp',
  command: [
    py, '-c',
    'import os,shutil,sys; root,app,stamp=sys.argv[1:4]; ' +
    'c=lambda s,d:(shutil.rmtree(os.path.join(app,d),True), shutil.copytree(os.path.join(root,s),os.path.join(app,d))); ' +
    'c("data/assets","data/assets"); c("data/resources","data/resources"); ' +
    'open(stamp,"w").write("ok\\n")',
    src_root, app_dir, '@OUTPUT@',
  ],
  build_by_default: false,
)
alias_target('wii-data', wii_data)
