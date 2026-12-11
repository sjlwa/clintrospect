wraio_core = static_library(
  'wraio_core',
  files(
    'execution/posix_process_runner.cpp',
  ),
  include_directories : wraio_include,
  dependencies : nlohmann_json,
  install : true,
)

wraio_dep = declare_dependency(
  link_with : wraio_core,
  include_directories : wraio_include,
  dependencies : nlohmann_json,
)

executable(
  'wraio',
  files('main.cpp'),
  include_directories : wraio_include,
  dependencies : wraio_dep,
  install : true,
)
