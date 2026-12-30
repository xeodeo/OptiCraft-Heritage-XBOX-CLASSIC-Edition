project('OptiCraftHeritage', ['c', 'cpp'],
  version: '1.7.3',
  meson_version: '>=1.3.0',
  default_options: [
    'warning_level=0',
    'cpp_std=c++17',
    'default_library=static',
    'b_staticpic=false',
  ],
)

fs = import('fs')
py = import('python').find_installation('python3')
cc = meson.get_compiler('c')
cpp = meson.get_compiler('cpp')
src_root = meson.project_source_root()

# Platform dispatch, mirroring the CMake toolchain files: the generated cross
# files set the 'platform' option (ps2/wii/xbox) exactly like they used to
# define PS2 / NINTENDO_WII / XBOX; native builds fall through to the desktop.
platform = get_option('platform')
if platform == 'auto'
  system = host_machine.system()
  if system in ['ps2', 'wii', 'xbox']
    platform = system
  else
    platform = 'pc'
  endif
endif

if platform == 'ps2'
  subdir('meson/ps2')
elif platform == 'wii'
  subdir('meson/wii')
elif platform == 'xbox'
  subdir('meson/xbox')
else
  # --- Desktop target (common code + the PC tree) ---------------------------
  # Foreign console sources are never discovered, so adding a new Wii/PS2 .cpp
  # cannot silently enter a desktop link.
  fetch = run_command(py, files('scripts/meson/fetch_deps.py'), check: false)
  if fetch.returncode() != 0
    error('Failed to fetch vendored deps (SDL_net).\n' + fetch.stdout() + fetch.stderr())
  endif

  subdir('external/glad')
  subdir('external/SDL2')
  subdir('external/zlib')
  # SDL_net links against the SDL2 static target created above, so it must be
  # added afterwards.
  subdir('external/SDL_net')

  gl_dep = dependency('gl')
  threads_dep = dependency('threads')

  sel = run_command(py, files('scripts/meson/select_sources.py'),
    '--platform', 'pc',
    '--os', host_machine.system(),
    check: true,
  ).stdout().strip().split('\n')

  main_srcs = []
  strict_srcs = []
  foreach line : sel
    if line.startswith('main|')
      main_srcs += [line.split('|')[1]]
    elif line.startswith('strict|')
      strict_srcs += [line.split('|')[1]]
    endif
  endforeach

  inc_dirs = include_directories(
    'src',
    'src/pc',
    'src/net/minecraft/src',
    'src/mods',
    'external/stb',
    'external/miniaudio',
    'external/zlib/contrib/minizip',
    'external/mbedtls/include',
  )

  # StrictMathCompat reproduces the operation ordering of Java StrictMath/fdlibm.
  # On Broadway/PowerPC, contracting a multiply+add into FMA can change the last
  # bit; keep contraction disabled for these TUs only.
  strict_args = []
  if cpp.get_id() == 'gcc' or cpp.get_id() == 'clang'
    strict_args = ['-ffp-contract=off']
  elif cpp.get_id() == 'msvc'
    strict_args = ['/fp:strict']
  endif

  buildtype = get_option('buildtype')

  # CMake's Release/RelWithDebInfo/MinSizeRel flags all carry -DNDEBUG; meson's
  # buildtypes only add it for b_ndebug, so pass it explicitly.
  native17 = '0'
  if get_option('opticraft_native17')
    native17 = '1'
  endif
  common_args = ['-DMC_LOG_LEVEL=' + get_option('mc_log_level'),
                 '-DOPTICRAFT_NATIVE17=' + native17]
  if buildtype in ['debugoptimized', 'release', 'minsize']
    common_args += '-DNDEBUG'
  endif

  if get_option('pc_legacy_build')
    ptr_size = cpp.get_define('__SIZEOF_POINTER__')
    if ptr_size != '4'
      error('pc_legacy_build requires a 32-bit toolchain; use the gcc32-legacy build script')
    endif
    common_args += '-DPC_LEGACY_BUILD=1'
  endif

  link_args = []
  is_win = host_machine.system() == 'windows'

  if is_win
    common_args += ['-DMC_WIN32', '-DNOMINMAX', '-DWIN32_LEAN_AND_MEAN']
    extra_deps = [
      cpp.find_library('shell32'),
      cpp.find_library('psapi'),
      cpp.find_library('d3d9'),
    ]
    if cpp.get_id() == 'msvc'
      common_args += ['/MP', '/bigobj', '/utf-8']
    elif cpp.get_id() == 'gcc'
      # MinGW: -Wa,-mbig-obj because the game exceeds the standard COFF object
      # size; -static keeps the .exe standalone.
      common_args += ['-Wa,-mbig-obj']
      if buildtype == 'release'
        common_args += ['-Os']
        link_args += ['-s']
      else
        common_args += '-g'
      endif
      if get_option('pc_legacy_build')
        # Tune scheduling for Bonnell without raising the SSE2 ISA baseline.
        if buildtype == 'release'
          common_args += ['-O2', '-fomit-frame-pointer']
        else
          common_args += '-fno-omit-frame-pointer'
        endif
        common_args += ['-mtune=bonnell', '-fno-math-errno', '-fno-trapping-math']
      else
        common_args += '-fno-omit-frame-pointer'
      endif
      link_args += [
        '-static',
        '-fno-ident',
        '-fno-asynchronous-unwind-tables',
        '-fvisibility=hidden',
      ]
    endif
  elif host_machine.system() == 'darwin'
    common_args += '-DMC_MACOS'
    extra_deps = []
  elif host_machine.system() in ['linux', 'freebsd', 'openbsd', 'netbsd', 'dragonfly', 'sunos']
    common_args += '-DMC_LINUX'
    extra_deps = []
  else
    error('OptiCraft currently supports Windows, Linux and macOS only')
  endif

  # The strict-math sources keep their own object file so their flags cannot
  # leak into the rest of the renderer/world code.
  strict_lib = static_library('opticraft-strictmath', strict_srcs,
    include_directories: inc_dirs,
    c_args: common_args + strict_args,
    cpp_args: common_args + strict_args,
  )

  opticraft = executable('OptiCraft', main_srcs,
    include_directories: inc_dirs,
    c_args: common_args,
    cpp_args: common_args,
    link_args: link_args,
    link_whole: strict_lib,
    dependencies: [glad_dep, sdl2_dep, sdl2_net_dep, zlib_dep,
                   gl_dep, threads_dep] + extra_deps,
  )

  # Put every configuration in a predictable folder instead of beside Meson's
  # generated files (the CMake per-config RUNTIME_OUTPUT_DIRECTORY properties).
  if buildtype == 'debug'
    out_cfg = 'Debug'
  elif buildtype == 'release'
    out_cfg = 'Release'
  elif buildtype == 'debugoptimized'
    out_cfg = 'RelWithDebInfo'
  elif buildtype == 'minsize'
    out_cfg = 'MinSizeRel'
  else
    out_cfg = 'Plain'
  endif
  if get_option('pc_legacy_build') and buildtype == 'release'
    out_cfg = 'gcc32-legacy-release'
  endif

  custom_target('stage-opticraft',
    output: 'OptiCraft.' + out_cfg + '.staged',
    command: [
      py, files('scripts/meson/stage_binary.py'),
      opticraft, src_root / 'bin' / out_cfg, '@OUTPUT@',
    ],
    build_by_default: true,
  )

  # --- Tests ----------------------------------------------------------------
  # Mirrors opticraft_add_optional_test(): a test that is not present in this
  # source package is skipped with a status message instead of failing.
  if fs.is_dir('tests')
    foreach t : [
      ['IntCacheTests', ['tests/IntCacheTests.cpp', 'src/net/minecraft/src/IntCache.cpp'], []],
      ['Ps2MatrixStackTests', ['tests/Ps2MatrixStackTests.cpp', 'src/ps2/render/Ps2MatrixStack.cpp'], ['-DPS2_PLATFORM=1', '-DMC_LOG_LEVEL=0']],
      ['MathHelperFloorTests', ['tests/MathHelperFloorTests.cpp'], []],
      ['StructureReservationTests', ['tests/StructureReservationTests.cpp', 'src/net/minecraft/src/StructureBoundingBox.cpp'], []],
      ['WiiContainerCursorPolicyTests', ['tests/WiiContainerCursorPolicyTests.cpp'], []],
      ['Ps2LightFactorCacheTests', ['tests/Ps2LightFactorCacheTests.cpp', 'src/ps2/render/Ps2RenderLighting.cpp', 'src/ps2/render/Ps2MatrixStack.cpp'], ['-DPS2_PLATFORM=1', '-DMC_LOG_LEVEL=0']],
      ['WorldClientEntityIdentityTests', ['tests/WorldClientEntityIdentityTests.cpp'], []],
      ['JavaHashSetTests', ['tests/JavaHashSetTests.cpp', 'src/net/minecraft/src/ChunkCoordIntPair.cpp'], []],
      ['LocalStatsFormatTests', ['tests/LocalStatsFormatTests.cpp', 'src/net/minecraft/src/LocalStatsFormat.cpp'], []],
      ['PcLegacyBlockCollisionMathTests', ['tests/PcLegacyBlockCollisionMathTests.cpp'], []],
      ['EndDragonSpawnPolicyTests', ['tests/EndDragonSpawnPolicyTests.cpp'], []],
      ['ChunkMemoryPolicyTests', ['tests/ChunkMemoryPolicyTests.cpp'], ['-DPS2_PLATFORM=1', '-DMC_LOG_LEVEL=0']],
      ['Ps2MeshMemoryPolicyTests', ['tests/Ps2MeshMemoryPolicyTests.cpp'], ['-DPS2_PLATFORM=1', '-DMC_LOG_LEVEL=0']],
      ['Ps2FramePacingPolicyTests', ['tests/Ps2FramePacingPolicyTests.cpp'], ['-DPS2_PLATFORM=1', '-DMC_LOG_LEVEL=0']],
    ]
      if not fs.exists(t[1][0])
        message(t[0] + ' skipped: ' + t[1][0] + ' is not available in this source package')
      else
        test_cpp_args = t[2]
        if t[0] == 'JavaHashSetTests' and cpp.get_id() in ['gcc', 'clang']
          test_cpp_args += '-std=c++17'
        endif
        test_exe = executable(t[0], t[1],
          include_directories: include_directories('src'),
          c_args: t[2],
          cpp_args: test_cpp_args,
        )
        test(t[0], test_exe)
      endif
    endforeach
  endif
endif
