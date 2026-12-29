# Port of external/glad/CMakeLists.txt: a single static translation unit plus
# its public include directory.
glad_lib = static_library('glad', 'src/glad.c',
  include_directories: include_directories('include'),
)

glad_dep = declare_dependency(
  include_directories: include_directories('include'),
  link_with: glad_lib,
)
