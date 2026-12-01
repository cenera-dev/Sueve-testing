set(skips_file "${sueve_binary_dir}/sueve_process_skips_${CONFIG}.txt")

# check_allowed_skips(<name> <text of the file> EXIT <code> CONTAINS <text>
#                     [LACKS <text>])
function(check_allowed_skips name skips)
  cmake_parse_arguments(PARSE_ARGV 2 arg "" "EXIT;CONTAINS;LACKS" "")
  if(DEFINED arg_UNPARSED_ARGUMENTS OR DEFINED arg_KEYWORDS_MISSING_VALUES)
    message(FATAL_ERROR
      "${name}: ${arg_UNPARSED_ARGUMENTS} ${arg_KEYWORDS_MISSING_VALUES}")
  endif()
  require_process_values("${name}" sueve_process_own_main "${arg_EXIT}" "${arg_CONTAINS}" "")
  count_check()
  file(WRITE "${skips_file}" "${skips}")
  run_probe("" sueve_process_own_main exit_code output
    --strict "--allowed-skips=${skips_file}")
  file(REMOVE "${skips_file}")
  expect_exit_code(${name} "${exit_code}" ${arg_EXIT} "${output}")
  expect_contains(${name} "${output}" "${arg_CONTAINS}")
  if(DEFINED arg_LACKS)
    expect_lacks(${name} "${output}" "${arg_LACKS}")
  endif()
endfunction()

check_process(strict_with_a_good_test PROBE sueve_process_own_main EXIT 0
  CONTAINS "[  PASSED  ] 1 test.\n" LACKS "GATE"
  ARGUMENTS --strict --filter=*.WritesThroughStdCout)
check_process(strict_with_only_succeed PROBE sueve_process_passing EXIT 1
  CONTAINS "[  PASSED  ] 1 test.\n\ngate: only_succeed: ProcessTest.Passes\n GATE FAILED\n"
  ARGUMENTS --strict)
check_process(strict_without_a_match PROBE sueve_process_passing EXIT 1
  CONTAINS "\n\ngate: no_match\n GATE FAILED\n" ARGUMENTS --strict --filter=None.*)
check_process(strict_with_a_skip PROBE sueve_process_own_main EXIT 1
  CONTAINS "\n\ngate: skip_not_allowed: ProcessTest.Skips\n GATE FAILED\n"
  ARGUMENTS --strict)
check_process(strict_with_only_a_skip PROBE sueve_process_own_main EXIT 1
  CONTAINS "\ngate: no_tests_ran\n GATE FAILED\n" ARGUMENTS --strict --filter=*.Skips)
check_process(strict_with_a_failure PROBE sueve_process_failing EXIT 1
  CONTAINS " 1 FAILED TEST\n" LACKS "GATE" ARGUMENTS --strict)
check_process(strict_without_tests PROBE sueve_process_no_tests EXIT 3
  CONTAINS "No tests registered." ARGUMENTS --strict)
check_process(strict_with_a_registration_error PROBE sueve_process_duplicate EXIT 2
  CONTAINS "'ProcessTest.Duplicate'" ARGUMENTS --strict)
check_process(strict_list PROBE sueve_process_passing EXIT 0
  CONTAINS "ProcessTest.Passes\n" LACKS "GATE" ARGUMENTS --strict --list-tests)
check_process(strict_with_a_property PROBE sueve_process_property EXIT 0
  CONTAINS "[  PASSED  ] 1 test.\n" LACKS "GATE"
  ARGUMENTS --strict --filter=ProcessPasses.*)
check_process(strict_with_a_benchmark_as_a_test PROBE sueve_process_benchmark EXIT 0
  CONTAINS "[  PASSED  ] 1 test.\n" LACKS "GATE" ARGUMENTS --strict --filter=*.Measures)
check_process(strict_bench_without_ndebug PROBE sueve_process_benchmark EXIT 1
  CONTAINS "\n\ngate: bench_without_ndebug: ProcessTest.Measures\n GATE FAILED\n"
  ARGUMENTS --strict --bench --bench-samples=5 --bench-time=1)

check_process(failure_of_the_sink_in_the_gate PROBE sueve_process_gate_sink EXIT 0
  CONTAINS "event: Failed\nin the sink\nexit codes: 1 0\n")
check_process(failure_of_the_sink_in_the_gate_is_in_the_file PROBE sueve_process_gate_sink EXIT 0
  CONTAINS "\"message\":\"Failed\\u000ain the sink\"}],\"gate\":{\"strict\":true,\"passed\":false,"
  ARGUMENTS results)

check_allowed_skips(strict_with_an_allowed_skip "# reasons\r\n\r\nProcessTest.Skips # no reason\r\n"
  EXIT 0 CONTAINS "[  SKIPPED ] 1 test," LACKS "GATE")
check_allowed_skips(strict_with_another_allowed_skip "ProcessTest.Other\n"
  EXIT 1 CONTAINS "\ngate: skip_not_allowed: ProcessTest.Skips\n GATE FAILED\n")
check_process(allowed_skips_without_strict PROBE sueve_process_passing EXIT 2
  CONTAINS "sueve: error: --allowed-skips needs --strict\n" LACKS "[ RUN      ]"
  ARGUMENTS --allowed-skips=skips.txt)
check_process(allowed_skips_without_a_file PROBE sueve_process_passing EXIT 2
  CONTAINS "'sueve_missing_folder/skips.txt'. No test cases ran.\n" LACKS "[ RUN      ]"
  ARGUMENTS --strict --allowed-skips=sueve_missing_folder/skips.txt)
