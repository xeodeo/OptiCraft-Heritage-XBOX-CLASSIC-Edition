# Port of external/zlib/CMakeLists.txt for the configuration this project uses:
# the static library only (ZLIB_BUILD_EXAMPLES=OFF, the shared zlib target is
# never referenced by the game and so is not built).
cc = meson.get_compiler('c')

cdata = configuration_data()
cdata.set10('Z_HAVE_UNISTD_H', cc.has_header('unistd.h'))

zlib_args = []
if cc.sizeof('off64_t', prefix: '#include <sys/types.h>\n#include <stdint.h>\n#include <stddef.h>',
    args: ['-D_LARGEFILE64_SOURCE=1']) != 0
  zlib_args += '-D_LARGEFILE64_SOURCE=1'
endif
if not cc.has_function('fseeko')
  zlib_args += '-DNO_FSEEKO'
endif
if cpp.get_id() == 'msvc'
  zlib_args += ['-D_CRT_SECURE_NO_DEPRECATE', '-D_CRT_NONSTDC_NO_DEPRECATE']
endif

configure_file(input: 'zconf.h.cmakein', output: 'zconf.h',
  configuration: cdata, format: 'cmake')

zlib_inc = include_directories('.')
zlib_sources = files(
  'adler32.c', 'compress.c', 'crc32.c', 'deflate.c', 'gzclose.c', 'gzlib.c',
  'gzread.c', 'gzwrite.c', 'inflate.c', 'infback.c', 'inftrees.c',
  'inffast.c', 'trees.c', 'uncompr.c', 'zutil.c',
)

# CMake names the static library "z" on UNIX and "zlibstatic" elsewhere.
if host_machine.system() == 'windows'
  zlib_name = 'zlibstatic'
else
  zlib_name = 'z'
endif

zlibstatic = static_library(zlib_name, zlib_sources,
  include_directories: zlib_inc,
  c_args: zlib_args,
  pic: false,
)

zlib_dep = declare_dependency(
  include_directories: zlib_inc,
  link_with: zlibstatic,
)
