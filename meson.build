project('Hyprspace', 'cpp',
  version: '0.1',
  default_options: ['buildtype=release'],
)

cpp_compiler = meson.get_compiler('cpp')
if cpp_compiler.has_argument('-std=c++23')
  add_global_arguments('-std=c++23', language: 'cpp')
elif cpp_compiler.has_argument('-std=c++2b')
  add_global_arguments('-std=c++2b', language: 'cpp')
else
  error('Could not configure current C++ compiler (' + cpp_compiler.get_id() + ' ' + cpp_compiler.version() + ') with required C++ standard (C++23)')
endif

add_project_arguments([ '-DWLR_USE_UNSTABLE' ], language: 'cpp')

src = files(
  'src/Input.cpp',
  'src/Layout.cpp',
  'src/Lua.cpp',
  'src/Overview.cpp',
  'src/RedrawScheduler.cpp',
  'src/Render.cpp',
  'src/SurfaceTracker.cpp',
  'src/WindowPlacement.cpp',
  'src/main.cpp',
)

# Match the Makefile. GNU unique symbols can keep a plugin mapped after dlclose.
shared_module(meson.project_name(), src,
  cpp_args: cpp_compiler.get_supported_arguments('-fno-gnu-unique'),
  dependencies: [
    dependency('hyprland'),
    dependency('pixman-1'),
    dependency('libdrm'),
    dependency('lua'),
  ],
  install: true,
)

edge_scroll_test = executable('edge-scroll-test', 'tests/edge_scroll.cc',
  include_directories: include_directories('src'))
test('edge scroll', edge_scroll_test)

app_rules_test = executable('app-rules-test', 'tests/app_rules.cc',
  include_directories: include_directories('src'))
test('app rules', app_rules_test)
