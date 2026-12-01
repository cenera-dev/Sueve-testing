set(baseline_file "${sueve_binary_dir}/sueve_process_baseline_${CONFIG}.json")
set(bench_flags --bench --bench-samples=5 --bench-time=1)

# A run of the benchmark probe. Its times are then replaced, so that the
# comparison does not depend on a real time.
function(make_baseline out_text)
  run_probe("" sueve_process_benchmark exit_code output
    ${bench_flags} "--results=${baseline_file}")
  file(READ "${baseline_file}" text)
  file(REMOVE "${baseline_file}")
  if(NOT exit_code STREQUAL "0" OR NOT text MATCHES "\"median_ns\":[0-9]")
    message(FATAL_ERROR "no results for the baseline: ${exit_code}\n${output}\n${text}")
  endif()
  set(${out_text} "${text}" PARENT_SCOPE)
endfunction()

function(with_times text time out_text)
  string(REGEX REPLACE "\"(median|low|high|min|max)_ns\":[^,}]*"
    "\"\\1_ns\":${time}" text "${text}")
  set(${out_text} "${text}" PARENT_SCOPE)
endfunction()

# check_baseline(<name> <text of the baseline> EXIT <code> CONTAINS <text>
#                [LACKS <text>] [ARGUMENTS ...])
function(check_baseline name baseline)
  cmake_parse_arguments(PARSE_ARGV 2 arg "" "EXIT;CONTAINS;LACKS" "ARGUMENTS")
  if(DEFINED arg_UNPARSED_ARGUMENTS OR DEFINED arg_KEYWORDS_MISSING_VALUES)
    message(FATAL_ERROR
      "${name}: ${arg_UNPARSED_ARGUMENTS} ${arg_KEYWORDS_MISSING_VALUES}")
  endif()
  require_process_values("${name}" sueve_process_benchmark "${arg_EXIT}" "${arg_CONTAINS}" "")
  count_check()
  file(WRITE "${baseline_file}" "${baseline}")
  run_probe("" sueve_process_benchmark exit_code output
    ${bench_flags} "--baseline=${baseline_file}" ${arg_ARGUMENTS})
  file(REMOVE "${baseline_file}")
  expect_exit_code(${name} "${exit_code}" ${arg_EXIT} "${output}")
  expect_contains(${name} "${output}" "${arg_CONTAINS}")
  if(DEFINED arg_LACKS)
    expect_lacks(${name} "${output}" "${arg_LACKS}")
  endif()
endfunction()

make_baseline(recorded)
with_times("${recorded}" 1e-9 fast_baseline)
with_times("${recorded}" 1e18 slow_baseline)
string(REPLACE "\"ndebug\":false" "\"ndebug\":true" other_baseline "${fast_baseline}")

check_baseline(regression "${fast_baseline}" EXIT 0
  CONTAINS "[    BENCH ] ProcessTest.Measures: regression +"
  LACKS "The baseline has a different")
check_baseline(regression_shows_the_baseline "${fast_baseline}" EXIT 0
  CONTAINS "% (baseline median 1e-09 ns)\n[       OK ] ProcessTest.Measures")
check_baseline(regression_at_the_end "${fast_baseline}" EXIT 0
  CONTAINS "[  PASSED  ] 1 test.\n\n 1 BENCHMARK REGRESSION\n")
check_baseline(faster "${slow_baseline}" EXIT 0
  CONTAINS "[  PASSED  ] 1 test.\n" LACKS "REGRESSION")
check_baseline(faster_has_no_line "${slow_baseline}" EXIT 0
  CONTAINS "[  PASSED  ] 1 test.\n" LACKS "regression")
check_baseline(baseline_of_another_build "${other_baseline}" EXIT 0
  CONTAINS "The baseline has a different compiler, pointer size or NDEBUG. The benchmarks are not compared.\n[==========]"
  LACKS "regression")
check_baseline(baseline_of_an_incomplete_run "{\"schema\":\"sueve-results/1\",\"state\":\"incomplete\"}" EXIT 2
  CONTAINS "the file is incomplete. No test cases ran.\n" LACKS "[ RUN      ]")
check_baseline(damaged_baseline "{\"schema\"" EXIT 2
  CONTAINS "invalid JSON at offset 9 (unexpected end). No test cases ran.\n" LACKS "[ RUN      ]")
check_baseline(baseline_and_list "x" EXIT 0
  CONTAINS "ProcessTest.Measures\n" LACKS "baseline" ARGUMENTS --list-tests)

check_baseline(threshold_above_the_change "${fast_baseline}" EXIT 0
  CONTAINS "[  PASSED  ] 1 test.\n" LACKS "regression"
  ARGUMENTS --bench-threshold=1e300)
check_process(negative_threshold PROBE sueve_process_benchmark EXIT 2
  CONTAINS "invalid value '-1' for --bench-threshold: expected" LACKS "[ RUN      ]"
  ARGUMENTS --bench --bench-threshold=-1)

check_process(threshold_without_bench PROBE sueve_process_benchmark EXIT 2
  CONTAINS "sueve: error: --bench-threshold needs --bench\n" LACKS "[ RUN      ]"
  ARGUMENTS --bench-threshold=5)

check_baseline(fail_on_regression "${fast_baseline}" EXIT 1
  CONTAINS "[  PASSED  ] 1 test.\n\n 1 BENCHMARK REGRESSION\n" LACKS "FAILED"
  ARGUMENTS --fail-on-regression)
check_baseline(fail_on_regression_and_repeat "${fast_baseline}" EXIT 1
  CONTAINS "(iteration 2)" ARGUMENTS --fail-on-regression --repeat=2)
check_baseline(fail_on_regression_without_a_regression "${slow_baseline}" EXIT 0
  CONTAINS "[  PASSED  ] 1 test.\n" ARGUMENTS --fail-on-regression)
check_baseline(fail_on_regression_and_another_build "${other_baseline}" EXIT 2
  CONTAINS "The baseline has a different compiler, pointer size or NDEBUG. No test cases ran.\n"
  LACKS "[ RUN      ]" ARGUMENTS --fail-on-regression)
string(REGEX REPLACE "\"results\":.*" "\"results\":[]}]}" empty_baseline "${fast_baseline}")
check_baseline(fail_on_regression_and_an_empty_baseline "${empty_baseline}" EXIT 2
  CONTAINS ".json' has no benchmarks. No test cases ran.\n" LACKS "[ RUN      ]"
  ARGUMENTS --fail-on-regression)
check_baseline(empty_baseline "${empty_baseline}" EXIT 0
  CONTAINS "[  PASSED  ] 1 test.\n" LACKS "has no benchmarks")
check_process(fail_on_regression_without_bench PROBE sueve_process_benchmark EXIT 2
  CONTAINS "sueve: error: --fail-on-regression needs --bench\n" LACKS "[ RUN      ]"
  ARGUMENTS --fail-on-regression)
check_process(fail_on_regression_without_a_baseline PROBE sueve_process_benchmark EXIT 2
  CONTAINS "sueve: error: --fail-on-regression needs --baseline\n" LACKS "[ RUN      ]"
  ARGUMENTS --bench --fail-on-regression)

# A relative path: check_process() accepts no bracket, and a build path can have one.
check_process(missing_baseline PROBE sueve_process_benchmark EXIT 2
  CONTAINS "'sueve_missing_folder/base.json'. No test cases ran.\n" LACKS "[ RUN      ]"
  ARGUMENTS --bench --baseline=sueve_missing_folder/base.json)
check_process(baseline_without_bench PROBE sueve_process_benchmark EXIT 2
  CONTAINS "sueve: error: --baseline needs --bench\n" LACKS "[ RUN      ]"
  ARGUMENTS --baseline=base.json)
check_process(baseline_with_an_empty_value PROBE sueve_process_benchmark EXIT 2
  CONTAINS "invalid value '' for --baseline: expected a file path" LACKS "[ RUN      ]"
  ARGUMENTS --bench --baseline=)

# The run reads the baseline and then writes its results to the same file.
function(check_baseline_and_results_in_one_file)
  set(name baseline_and_results_in_one_file)
  count_check()
  file(WRITE "${baseline_file}" "${fast_baseline}")
  run_probe("" sueve_process_benchmark exit_code output
    ${bench_flags} "--baseline=${baseline_file}" "--results=${baseline_file}")
  file(READ "${baseline_file}" results)
  file(REMOVE "${baseline_file}")
  expect_exit_code(${name} "${exit_code}" 0 "${output}")
  expect_contains(${name} "${output}" "regression +")
  expect_contains(${name} "${results}" "\"baseline\":{\"median_ns\":1e-09,")
  expect_contains(${name} "${results}" "\"verdict\":\"regression\"}")
endfunction()
check_baseline_and_results_in_one_file()

function(check_one_file_with_fail_on_regression)
  set(name one_file_with_fail_on_regression)
  count_check()
  file(WRITE "${baseline_file}" "old file")
  run_probe("" sueve_process_benchmark exit_code output
    ${bench_flags} "--baseline=${baseline_file}" "--results=${baseline_file}"
    --fail-on-regression)
  file(READ "${baseline_file}" results)
  file(REMOVE "${baseline_file}")
  expect_exit_code(${name} "${exit_code}" 2 "${output}")
  expect_contains(${name} "${output}"
    "sueve: error: --results and --baseline name the same file with --fail-on-regression\n")
  if(NOT results STREQUAL "old file")
    report_check_failure(${name} "the file is now: ${results}")
  endif()
endfunction()
check_one_file_with_fail_on_regression()
