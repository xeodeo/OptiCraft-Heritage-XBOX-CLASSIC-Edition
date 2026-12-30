# Vendored SDL2 (static). Meson port for OptiCraft's desktop target.

cc_sdl = meson.get_compiler('c')
py_sdl = import('python').find_installation('python3')

sdl_cfg_dir = join_paths(meson.current_build_dir(), 'sdlcfg')
run_command(py_sdl, meson.project_source_root() / 'scripts/meson/gen_sdl2_config.py', sdl_cfg_dir, check: true)

sdl_inc = [include_directories('.'), include_directories('include'), include_directories('src')]
sdl_args = ['-DSDL_STATIC_LIB', '-DHAVE_LIBC', '-DUSING_GENERATED_CONFIG_H', '-I' + sdl_cfg_dir]
if host_machine.system() == 'windows'
  sdl_args += ['-DWIN32', '-D_WINDOWS']
elif host_machine.system() == 'linux'
  sdl_args += ['-D__LINUX__', '-D__UNIX__']
elif host_machine.system() == 'darwin'
  sdl_args += ['-D__MACOSX__', '-D__UNIX__']
endif

sdl_list = run_command(py_sdl, meson.project_source_root() / 'scripts/meson/glob_sdl2.py',
  meson.current_source_dir(), host_machine.system(), check: true).stdout().strip()

sdl_sources = []
foreach line : sdl_list.split('\n')
  line = line.strip()
  if line != ''
    sdl_sources += files(line)
  endif
endforeach

deps = [cc_sdl.find_library('m', required: false)]
if host_machine.system() == 'linux'
  deps += [dependency('threads'), cc_sdl.find_library('dl', required: false)]
  deps += dependency('x11', required: false)
  deps += dependency('xi', required: false)
  deps += dependency('xext', required: false)
  deps += dependency('xcursor', required: false)
  deps += dependency('xinerama', required: false)
  deps += dependency('xrandr', required: false)
  deps += dependency('xfixes', required: false)
  deps += dependency('xkbcommon', required: false)
  deps += dependency('libpulse-simple', required: false)
  deps += dependency('libpulse', required: false)
  deps += dependency('alsa', required: false)
elif host_machine.system() == 'windows'
  foreach lib : ['user32','gdi32','winmm','imm32','ole32','oleaut32','version','uuid','advapi32','setupapi','shell32','dinput8']
    deps += cc_sdl.find_library(lib, required: false)
  endforeach
elif host_machine.system() == 'darwin'
  deps += dependency('appleframeworks', modules: ['Cocoa','IOKit','CoreVideo','CoreAudio','AudioToolbox','ForceFeedback','Carbon','Metal','GameController','CoreHaptics','QuartzCore'], required: false)
endif

sdl2_static = static_library('SDL2-static', sdl_sources,
  include_directories: sdl_inc,
  c_args: sdl_args,
  dependencies: deps,
  pic: false,
)

sdl2_dep = declare_dependency(
  link_with: sdl2_static,
  include_directories: include_directories('include'),
  compile_args: ['-DSDL_STATIC_LIB'],
  dependencies: deps,
)
