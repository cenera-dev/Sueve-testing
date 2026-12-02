set(results_file "${sueve_binary_dir}/sueve_process_results_${CONFIG}.json")
set(incomplete_results "{\"schema\":\"sueve-results/1\",\"state\":\"incomplete\"}")
set(complete_results "{\"schema\":\"sueve-results/1\",\"state\":\"complete\"")

# check_results(<name> PROBE <probe> EXIT <code> CONTAINS <text of the file>
#               [ARGUMENTS ...])
function(check_results name)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "PROBE;EXIT;CONTAINS" "ARGUMENTS")
  if(DEFINED arg_UNPARSED_ARGUMENTS OR DEFINED arg_KEYWORDS_MISSING_VALUES)
    message(FATAL_ERROR
      "${name}: ${arg_UNPARSED_ARGUMENTS} ${arg_KEYWORDS_MISSING_VALUES}")
  endif()
  require_process_values("${name}" "${arg_PROBE}" "${arg_EXIT}" "${arg_CONTAINS}" "")
  count_check()
  file(WRITE "${results_file}" "old file")
  run_probe("" ${arg_PROBE} exit_code output
    "--results=${results_file}" ${arg_ARGUMENTS})
  set(results "no file")
  if(EXISTS "${results_file}")
    file(READ "${results_file}" results)
    file(REMOVE "${results_file}")
  endif()
  expect_exit_code(${name} "${exit_code}" ${arg_EXIT} "${output}")
  expect_contains(${name} "${results}" "${arg_CONTAINS}")
endfunction()

function(check_no_results name probe exit)
  count_check()
  file(REMOVE "${results_file}")
  run_probe("" ${probe} exit_code output "--results=${results_file}" ${ARGN})
  expect_exit_code(${name} "${exit_code}" ${exit} "${output}")
  if(EXISTS "${results_file}")
    report_check_failure(${name} "the file exists")
    file(REMOVE "${results_file}")
  endif()
endfunction()

check_results(results_of_a_passed_run PROBE sueve_process_passing EXIT 0
  CONTAINS "${complete_results},\"exit_code\":0,")
check_results(results_of_a_failed_run PROBE sueve_process_failing EXIT 1
  CONTAINS "${complete_results},\"exit_code\":1,")
check_results(results_after_a_crash PROBE sueve_process_crash EXIT 99
  CONTAINS "${incomplete_results}")
check_results(results_of_a_registration_error PROBE sueve_process_duplicate EXIT 2
  CONTAINS "'ProcessTest.Duplicate' is registered more than once.")
check_results(results_without_tests PROBE sueve_process_no_tests EXIT 3
  CONTAINS "${complete_results},\"exit_code\":3,")
check_results(results_with_the_skip_exit_code PROBE sueve_process_own_main EXIT 77
  CONTAINS "${complete_results},\"exit_code\":77," ARGUMENTS --skip-exit-code=77)
check_results(results_without_a_match PROBE sueve_process_passing EXIT 0
  CONTAINS "No tests matched the filter 'None.*'." ARGUMENTS --filter=None.*)
check_results(results_of_bench PROBE sueve_process_benchmark EXIT 0
  CONTAINS "\"median_ns\":" ARGUMENTS --bench --bench-samples=5 --bench-time=1)
check_results(results_have_ndebug PROBE sueve_process_benchmark EXIT 0
  CONTAINS "\"ndebug\":false" ARGUMENTS --filter=*.Passes)
check_results(results_of_a_usage_error PROBE sueve_process_passing EXIT 2
  CONTAINS "old file" ARGUMENTS --bogus)
check_results(results_of_help PROBE sueve_process_passing EXIT 0
  CONTAINS "old file" ARGUMENTS --help)

check_no_results(no_results_of_a_list sueve_process_passing 0 --list-tests)

# With a parent project, sueve_build_dir is the build folder of the parent.
# Only the checks of a parent project can fail here: in the build of sueve
# alone, the two folders are the same.
function(check_relative_results_in_the_folder_of_sueve)
  set(name relative_results_in_the_folder_of_sueve)
  count_check()
  set(relative_results "sueve_process_relative_${CONFIG}.json")
  file(REMOVE "${sueve_binary_dir}/${relative_results}")
  run_probe("" sueve_process_passing exit_code output "--results=${relative_results}")
  expect_exit_code(${name} "${exit_code}" 0 "${output}")
  if(NOT EXISTS "${sueve_binary_dir}/${relative_results}")
    report_check_failure(${name} "the probe did not run in ${sueve_binary_dir}")
  endif()
  file(REMOVE "${sueve_binary_dir}/${relative_results}"
    "${sueve_build_dir}/${relative_results}")
endfunction()
check_relative_results_in_the_folder_of_sueve()

check_process(results_without_a_value PROBE sueve_process_passing EXIT 2
  CONTAINS "--results needs a value: --results=FILE" LACKS "[ RUN      ]"
  ARGUMENTS --results)
check_process(results_with_an_empty_value PROBE sueve_process_passing EXIT 2
  CONTAINS "invalid value '' for --results: expected a file path" LACKS "[ RUN      ]"
  ARGUMENTS --results=)
# A relative path: check_process() accepts no bracket in ARGUMENTS, and a build
# path can have one.
check_process(results_in_a_missing_folder PROBE sueve_process_passing EXIT 2
  CONTAINS "'sueve_missing_folder/results.json'. No test cases ran.\n" LACKS "[ RUN      ]"
  ARGUMENTS --results=sueve_missing_folder/results.json)
check_process(results_in_a_missing_folder_and_no_tests PROBE sueve_process_no_tests EXIT 2
  CONTAINS "No test cases ran.\nNo tests registered."
  ARGUMENTS --results=sueve_missing_folder/results.json)
check_process(results_with_an_own_file_system PROBE sueve_process_own_file_system EXIT 0
  CONTAINS "\nresults.json: ${complete_results}" LACKS "nested.json: ")
# The text ends a line in the console, and a JSON string in the file.
foreach(call IN ITEMS file_system first_write)
  check_process(failure_in_${call} PROBE sueve_process_own_file_system EXIT 1
    CONTAINS "\nin ${call}\n" ARGUMENTS ${call})
  check_process(failure_in_${call}_is_in_the_file PROBE sueve_process_own_file_system EXIT 1
    CONTAINS "in ${call}\"" ARGUMENTS ${call})
  check_process(failure_in_${call}_is_in_the_exit_code_of_the_file
    PROBE sueve_process_own_file_system EXIT 1
    CONTAINS "\nresults.json: ${complete_results},\"exit_code\":1," ARGUMENTS ${call})
endforeach()
check_process(failure_in_second_write PROBE sueve_process_own_file_system EXIT 1
  CONTAINS "\nin second_write\n" ARGUMENTS second_write)
check_process(failure_in_a_refused_first_write PROBE sueve_process_own_file_system EXIT 2
  CONTAINS "\nin first_write\nCannot write the results file 'results.json'. No test cases ran.\n"
  LACKS "[ RUN      ]" ARGUMENTS first_write first_write)
check_process(no_complete_file_after_a_refused_first_write PROBE sueve_process_own_file_system EXIT 2
  CONTAINS "results.json: ${incomplete_results}\n" LACKS "results.json: ${complete_results}"
  ARGUMENTS first_write first_write)
check_process(start_file_with_an_own_file_system PROBE sueve_process_own_file_system EXIT 0
  CONTAINS "results.json: ${incomplete_results}\n[==========] Running 2 tests")
