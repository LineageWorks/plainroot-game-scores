project(
  'plainroot-game-scores',
  ['c', 'cpp'],
  version: '0.1.0',
  meson_version: '>= 1.3.0',
  default_options: ['warning_level=3', 'cpp_std=c++23'],
)

core = dependency('plainroot-core')
headers = include_directories('include')
symbol_map = files('plainroot-game-scores.map')

scores_library = shared_library(
  'plainroot-game-scores',
  'src/scores.cpp',
  dependencies: core,
  include_directories: headers,
  gnu_symbol_visibility: 'hidden',
  cpp_args: ['-fvisibility-inlines-hidden'],
  link_args: ['-Wl,--version-script=' + (meson.current_source_dir() / 'plainroot-game-scores.map')],
  link_depends: symbol_map,
  version: meson.project_version(),
  soversion: '0',
  install: true,
)

install_headers(
  'include/plainroot/games/scores.h',
  'include/plainroot/games/scores.hpp',
  subdir: 'plainroot/games',
)

import('pkgconfig').generate(
  scores_library,
  description: 'Local score tables for Plainroot Games',
  requires_private: core,
)

scores_test = executable(
  'scores-test',
  'tests/scores_test.c',
  include_directories: headers,
  link_with: scores_library,
)
test('Game scores C API', scores_test)
