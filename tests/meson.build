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

helper_dir = meson.current_build_dir()
fixture_dir = join_paths(meson.current_source_dir(), 'fixtures')

unit_tests = executable(
  'wraio_unit_tests',
  files(
    'unit/core_model_test.cpp',
    'unit/generic_parser_test.cpp',
    'unit/process_runner_test.cpp',
  ),
  include_directories : wraio_include,
  dependencies : [wraio_dep, gtest_dep],
  cpp_args : [
    '-DWRAIO_HELPER_DIR="' + helper_dir + '"',
    '-DWRAIO_FIXTURE_DIR="' + fixture_dir + '"',
  ],
)

test(
  'unit',
  unit_tests,
  depends : [emit_both, big_output, signal_self, spawn_child, exit_with],
  timeout : 60,
)
