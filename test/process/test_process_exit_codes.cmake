check_process(passes PROBE sueve_process_passing EXIT 0
  CONTAINS "[  PASSED  ] 1 test.\n")
check_process(fails PROBE sueve_process_failing EXIT 1
  CONTAINS "[  FAILED  ] ProcessTest.Fails\n\n 1 FAILED TEST\n")
check_process(break_on_failure_without_a_debugger PROBE sueve_process_failing EXIT 1
  CONTAINS "[  FAILED  ] ProcessTest.Fails\n\n 1 FAILED TEST\n" ARGUMENTS --break-on-failure)
check_process(fails_with_objects PROBE sueve_process_failing_objects EXIT 1
  CONTAINS "[  FAILED  ] ProcessTest.Fails\n\n 1 FAILED TEST\n")
check_process(no_tests PROBE sueve_process_no_tests EXIT 3
  CONTAINS "No tests registered.")
check_process(duplicate PROBE sueve_process_duplicate EXIT 2
  CONTAINS "'ProcessTest.Duplicate'" LACKS "[ RUN      ]")
check_process(equal_test_and_benchmark PROBE sueve_process_equal_benchmark EXIT 2
  CONTAINS "'ProcessTest.Passes' is registered more than once" LACKS "[ RUN      ]")
check_process(equal_test_and_property PROBE sueve_process_equal_property EXIT 2
  CONTAINS "'ProcessTest.Passes' is registered more than once" LACKS "[ RUN      ]")
check_process(equal_benchmark_and_property PROBE sueve_process_equal_kinds EXIT 2
  CONTAINS "'ProcessTest.Passes' is registered more than once" LACKS "[ RUN      ]")
check_process(own_main PROBE sueve_process_own_main EXIT 0
  CONTAINS "leftover\nNote: filter = ProcessTest.*\n[==========] Running 2 tests"
  ARGUMENTS leftover --filter=ProcessTest.*)
check_process(skips PROBE sueve_process_own_main EXIT 0
  CONTAINS "[  PASSED  ] 0 tests.\n[  SKIPPED ] 1 test," ARGUMENTS --filter=*.Skips)
check_process(skip_exit_code PROBE sueve_process_own_main EXIT 77
  CONTAINS "[  PASSED  ] 1 test.\n[  SKIPPED ] 1 test," ARGUMENTS --skip-exit-code=77)
check_process(skip_exit_code_without_a_skip PROBE sueve_process_passing EXIT 0
  CONTAINS "[  PASSED  ] 1 test.\n" ARGUMENTS --skip-exit-code=77)
check_process(skip_exit_code_with_a_failed_gate PROBE sueve_process_own_main EXIT 1
  CONTAINS "\ngate: skip_not_allowed: ProcessTest.Skips\n" ARGUMENTS --strict --skip-exit-code=77)
check_process(skip_exit_code_with_a_list PROBE sueve_process_own_main EXIT 0
  CONTAINS "ProcessTest.Skips\n" ARGUMENTS --skip-exit-code=77 --list-tests)
check_process(skip_exit_code_outside_the_range PROBE sueve_process_passing EXIT 2
  CONTAINS "sueve: error: invalid value '3' for --skip-exit-code: expected 0 or an integer of 4 to 255\n"
  LACKS "[ RUN      ]" ARGUMENTS --skip-exit-code=3)
check_process(writes_through_cout PROBE sueve_process_own_main EXIT 0
  CONTAINS "[  PASSED  ] 1 test.\n" ARGUMENTS --filter=*.WritesThroughStdCout)

check_process(static_failure PROBE sueve_process_static_failure EXIT 1
  CONTAINS "error: \n" LACKS "[  FAILED  ]")
check_process(static_failure_without_match PROBE sueve_process_static_failure EXIT 1
  CONTAINS "error: \n" ARGUMENTS --filter=None.*)
check_process(static_failure_with_list PROBE sueve_process_static_failure EXIT 0
  CONTAINS "ProcessTest.Passes\n" LACKS "error" ARGUMENTS --list-tests)
check_process(exit_failure PROBE sueve_process_exit_failure EXIT 0
  CONTAINS "[  SKIPPED ] ProcessTest.Skips\nkept file name\nreported at exit\n")
check_process(exit_run_without_ndebug PROBE sueve_process_exit_run EXIT 0
  CONTAINS "in a release build.\n")
check_process(exit_run_with_an_earlier_failure PROBE sueve_process_exit_run EXIT 0
  CONTAINS "error: reported after the run\n")
check_process(early_exit_run PROBE sueve_process_early_exit_run EXIT 2
  CONTAINS "sueve: error: sueve destroyed the list of test cases before this run. No test cases ran.\n"
  LACKS "No tests registered")
check_process(early_exit_run_after_a_passed_run PROBE sueve_process_early_exit_run EXIT 2
  CONTAINS "[  PASSED  ] 1 test.\n" LACKS "[  FAILED  ]")
check_process(early_exit_stored_run PROBE sueve_process_early_exit_stored_run EXIT 2
  CONTAINS "sueve: error: sueve destroyed the list of test cases before this run. No test cases ran.\n"
  LACKS "No tests registered")
check_process(early_exit_stored_run_after_a_passed_run
  PROBE sueve_process_early_exit_stored_run EXIT 2
  CONTAINS "[  PASSED  ] 1 test.\n" LACKS "[  FAILED  ]")
check_process(early_exit_stored_run_after_the_help
  PROBE sueve_process_early_exit_stored_run EXIT 2
  CONTAINS "sueve: error: sueve destroyed the list of test cases before this run. No test cases ran.\n"
  ARGUMENTS --help)

check_process(leftover_argument PROBE sueve_process_passing EXIT 2
  CONTAINS "leftover" LACKS "[ RUN      ]" ARGUMENTS leftover)
check_process(leftover_argument_before_a_flag PROBE sueve_process_passing EXIT 2
  CONTAINS "leftover" LACKS "ProcessTest.Passes" ARGUMENTS leftover --list-tests)
check_process(invalid_value PROBE sueve_process_passing EXIT 2
  CONTAINS "'x'" LACKS "[ RUN      ]" ARGUMENTS --seed=x)
check_process(unknown_flag PROBE sueve_process_passing EXIT 2
  CONTAINS "--bogus" LACKS "[ RUN      ]" ARGUMENTS --bogus)
check_process(no_match PROBE sueve_process_failing EXIT 0
  CONTAINS "No tests matched the filter 'None.*'." ARGUMENTS --filter=None.*)
check_process(help PROBE sueve_process_passing EXIT 0
  CONTAINS "--filter=" LACKS "[ RUN      ]" ARGUMENTS --help --bogus)
check_process(list PROBE sueve_process_passing EXIT 0
  CONTAINS "ProcessTest.Passes\n" LACKS "[" ARGUMENTS --list-tests)

check_process(benchmark_as_a_test PROBE sueve_process_benchmark EXIT 0
  CONTAINS "[  PASSED  ] 2 tests.\n" LACKS "BENCH ]")
check_process(bench PROBE sueve_process_benchmark EXIT 0
  CONTAINS "[  PASSED  ] 1 test.\n" LACKS "ProcessTest.Passes" ARGUMENTS --bench)
check_process(bench_line PROBE sueve_process_benchmark EXIT 0
  CONTAINS "[ RUN      ] ProcessTest.Measures\n[    BENCH ] ProcessTest.Measures: median "
  ARGUMENTS --bench)
check_process(bench_samples PROBE sueve_process_benchmark EXIT 0
  CONTAINS ", 7 x " ARGUMENTS --bench --bench-samples=7 --bench-time=1)
check_process(bench_without_ndebug PROBE sueve_process_benchmark EXIT 0
  CONTAINS "in a release build.\n[==========] Running 1 test"
  ARGUMENTS --bench --bench-samples=5 --bench-time=1)
check_process(bench_list PROBE sueve_process_benchmark EXIT 0
  CONTAINS "ProcessTest.Measures\n" LACKS "ProcessTest.Passes"
  ARGUMENTS --bench --list-tests)
check_process(bench_with_value PROBE sueve_process_benchmark EXIT 2
  CONTAINS "--bench takes no value" LACKS "[ RUN      ]" ARGUMENTS --bench=1)
check_process(bench_samples_without_bench PROBE sueve_process_benchmark EXIT 2
  CONTAINS "sueve: error: --bench-samples needs --bench\n" LACKS "[ RUN      ]"
  ARGUMENTS --bench-samples=7)
check_process(bench_time_without_bench PROBE sueve_process_benchmark EXIT 2
  CONTAINS "sueve: error: --bench-time needs --bench\n" LACKS "[ RUN      ]"
  ARGUMENTS --bench-time=1)
check_process(no_benchmarks PROBE sueve_process_passing EXIT 3
  CONTAINS "No benchmarks registered." LACKS "[ RUN      ]" ARGUMENTS --bench)
check_process(param_fixture_without_a_value PROBE sueve_process_missing_param EXIT 3
  CONTAINS "sueve: error: get_param() needs a fixture that TEST_P makes. This fixture has no value.\n"
  LACKS "[  PASSED  ]" ARGUMENTS --filter=ProcessTest.*)
check_process(param_fixture_with_a_value PROBE sueve_process_missing_param EXIT 0
  CONTAINS "[  PASSED  ] 1 test.\n" ARGUMENTS --filter=One/*)

string(ASCII 27 escape)
check_process(no_color_in_a_pipe PROBE sueve_process_passing EXIT 0
  CONTAINS "[  PASSED  ]" LACKS "${escape}")
check_process(color_variable PROBE sueve_process_passing EXIT 0
  CONTAINS "${escape}[32m[  PASSED  ]" ENVIRONMENT SUEVE_COLOR=always)
check_process(filter_variable PROBE sueve_process_passing EXIT 0
  CONTAINS "No tests matched the filter 'None.*'." ENVIRONMENT SUEVE_FILTER=None.*)
check_process(seed_variable PROBE sueve_process_passing EXIT 2
  CONTAINS "invalid value 'x' for SUEVE_SEED:" ENVIRONMENT SUEVE_SEED=x)
check_process(seed_variable_is_used PROBE sueve_process_passing EXIT 0
  CONTAINS "Note: shuffle seed = 7\n" ENVIRONMENT SUEVE_SEED=7 ARGUMENTS --shuffle)
check_process(flag_overrides_variable PROBE sueve_process_passing EXIT 0
  CONTAINS "[  PASSED  ] 1 test.\n" ENVIRONMENT SUEVE_FILTER=None.* ARGUMENTS --filter=*)
check_process(color_flag_overrides_variable PROBE sueve_process_passing EXIT 0
  CONTAINS "[  PASSED  ]" LACKS "${escape}" ENVIRONMENT SUEVE_COLOR=always ARGUMENTS --color=never)
check_process(flag_hides_no_invalid_variable PROBE sueve_process_passing EXIT 2
  CONTAINS "invalid value 'x' for SUEVE_SEED:" ENVIRONMENT SUEVE_SEED=x ARGUMENTS --seed=1)
check_process(help_hides_invalid_variable PROBE sueve_process_passing EXIT 0
  CONTAINS "--filter=" LACKS "error" ENVIRONMENT SUEVE_SEED=x ARGUMENTS --help)

# check_process() gives the probe a pipe. The folder must be the folder of
# run_test_executable(); the relative results file shows the folder of this run.
function(check_no_color_in_a_file)
  count_check()
  set(file "${sueve_binary_dir}/sueve_process_output_${CONFIG}.txt")
  set(relative_results "sueve_process_output_${CONFIG}.json")
  file(REMOVE "${sueve_binary_dir}/${relative_results}")
  execute_process(COMMAND "${sueve_process_passing_file}" "--results=${relative_results}"
    WORKING_DIRECTORY "${sueve_binary_dir}"
    TIMEOUT ${TEST_TIMEOUT_SECONDS}
    RESULT_VARIABLE exit_code OUTPUT_FILE "${file}")
  file(READ "${file}" output)
  file(REMOVE "${file}")
  expect_exit_code(no_color_in_a_file "${exit_code}" 0 "${output}")
  expect_contains(no_color_in_a_file "${output}" "[  PASSED  ]")
  expect_lacks(no_color_in_a_file "${output}" "${escape}")
  if(NOT EXISTS "${sueve_binary_dir}/${relative_results}")
    report_check_failure(no_color_in_a_file "the probe did not run in ${sueve_binary_dir}")
  endif()
  file(REMOVE "${sueve_binary_dir}/${relative_results}")
endfunction()
check_no_color_in_a_file()
