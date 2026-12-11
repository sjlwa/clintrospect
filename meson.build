project(
  'clintrospect',
  'cpp',
  version : '0.1',
  meson_version : '>= 1.3.0',
  default_options : [
    'warning_level=3',
    'cpp_std=c++20',
  ],
)

nlohmann_json = dependency('nlohmann_json')

clintrospect_include = include_directories('include')

subdir('src')
subdir('tests')
