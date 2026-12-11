gtest_dep = dependency('gtest', main : true, required : false)

if not gtest_dep.found()
  message('GoogleTest not found; skipping tests')
  subdir_done()
endif

unit_tests = executable(
  'wraio_unit_tests',
  files('unit/core_model_test.cpp'),
  include_directories : wraio_include,
  dependencies : [wraio_dep, gtest_dep],
)

test(
  'unit',
  unit_tests,
  timeout : 60,
)
