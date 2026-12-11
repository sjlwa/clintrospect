wraio_core = static_library(
  'wraio_core',
  files(
    'cli/app.cpp',
    'cli/argument_parser.cpp',
    'cli/command_line.cpp',
    'discovery/discovery.cpp',
    'discovery/exploration_context.cpp',
    'discovery/explorer.cpp',
    'execution/posix_process_runner.cpp',
    'parser/argument_parser.cpp',
    'parser/command_entry_parser.cpp',
    'parser/generic_parser.cpp',
    'parser/option_parser.cpp',
    'parser/section_classifier.cpp',
    'parser/section_detector.cpp',
    'parser/usage_parser.cpp',
    'query/command_label.cpp',
    'query/command_renderer.cpp',
    'query/command_search.cpp',
    'query/section_renderer.cpp',
    'query/query_engine.cpp',
    'query/tree_renderer.cpp',
    'storage/json_storage.cpp',
    'storage/schema_validator.cpp',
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
