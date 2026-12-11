gtest_dep = dependency('gtest', main : true, required : false)

if not gtest_dep.found()
  message('GoogleTest not found; skipping tests')
  subdir_done()
endif

emit_both = executable('emit_both', files('helpers/emit_both.cpp'))
big_output = executable('big_output', files('helpers/big_output.cpp'))
signal_self = executable('signal_self', files('helpers/signal_self.cpp'))
spawn_child = executable('spawn_child', files('helpers/spawn_child.cpp'))
exit_with = executable('exit_with', files('helpers/exit_with.cpp'))
help_tree = executable('help_tree', files('helpers/help_tree.cpp'))

helper_dir = meson.current_build_dir()
fixture_dir = join_paths(meson.current_source_dir(), 'fixtures')
test_cpp_args = [
  '-DCLINTROSPECT_HELPER_DIR="' + helper_dir + '"',
  '-DCLINTROSPECT_FIXTURE_DIR="' + fixture_dir + '"',
]

unit_tests = executable(
  'clintrospect_unit_tests',
  files(
    'unit/command_line_test.cpp',
    'unit/command_renderer_test.cpp',
    'unit/core_model_test.cpp',
    'unit/explorer_test.cpp',
    'unit/generic_parser_test.cpp',
    'unit/json_storage_test.cpp',
    'unit/process_runner_test.cpp',
    'unit/query_engine_test.cpp',
    'unit/section_renderer_test.cpp',
    'unit/tree_renderer_test.cpp',
  ),
  include_directories : clintrospect_include,
  dependencies : [clintrospect_dep, gtest_dep],
  cpp_args : test_cpp_args,
)

test(
  'unit',
  unit_tests,
  depends : [emit_both, big_output, signal_self, spawn_child, exit_with],
  timeout : 60,
)

integration_tests = executable(
  'clintrospect_integration_tests',
  files('integration/explorer_integration_test.cpp'),
  include_directories : clintrospect_include,
  dependencies : [clintrospect_dep, gtest_dep],
  cpp_args : test_cpp_args,
)

test(
  'integration',
  integration_tests,
  depends : [help_tree],
  timeout : 120,
)
