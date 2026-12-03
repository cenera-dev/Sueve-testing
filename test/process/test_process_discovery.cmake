# sueve_discover_tests() in a small consumer project. Its executable is the
# probe, as an imported target, so the project needs no compiler. Discovery
# runs before the tests (PRE_TEST): the discovery after the build runs the same
# code from a build step.

set_property(GLOBAL APPEND PROPERTY SUEVE_USED_PROBES sueve_process_discovery)

cmake_path(GET CMAKE_COMMAND PARENT_PATH discovery_cmake_folder)
find_program(discovery_ctest NAMES ctest
  HINTS "${discovery_cmake_folder}" NO_DEFAULT_PATH NO_CACHE REQUIRED)

function(discovery_generator_arguments out)
  file(STRINGS "${sueve_build_dir}/CMakeCache.txt" lines
    REGEX "^CMAKE_GENERATOR(_PLATFORM|_INSTANCE)?:INTERNAL=.")
  set(arguments "")
  foreach(line IN LISTS lines)
    string(REGEX REPLACE "^CMAKE_GENERATOR(_PLATFORM|_INSTANCE)?:INTERNAL=" "" value "${line}")
    if(line MATCHES "^CMAKE_GENERATOR:")
      list(APPEND arguments -G "${value}")
    elseif(line MATCHES "^CMAKE_GENERATOR_PLATFORM:")
      list(APPEND arguments -A "${value}")
    else()
      list(APPEND arguments "-DCMAKE_GENERATOR_INSTANCE=${value}")
    endif()
  endforeach()
  set(${out} "${arguments}" PARENT_SCOPE)
endfunction()

# Writes and configures a project with the calls in ARGN, one call each.
function(configure_discovery_project name expected_exit_code out_folder out_output)
  set(folder "${sueve_build_dir}/process_discovery/${CONFIG}/${name}")
  file(REMOVE_RECURSE "${folder}")
  set(content "cmake_minimum_required(VERSION 3.24)\n")
  string(APPEND content "project(discovery_consumer NONE)\n")
  string(APPEND content "enable_testing()\n")
  string(APPEND content "include([==[${sueve_source_dir}/cmake/sueve_discover_tests.cmake]==])\n")
  string(APPEND content "add_executable(listed IMPORTED)\n")
  string(APPEND content "set_target_properties(listed PROPERTIES IMPORTED_LOCATION\n")
  string(APPEND content "  [==[${discovery_executable}]==])\n")
  foreach(call IN LISTS ARGN)
    string(APPEND content "sueve_discover_tests(listed DISCOVERY_MODE PRE_TEST ${call})\n")
  endforeach()
  file(WRITE "${folder}/source/CMakeLists.txt" "${content}")
  discovery_generator_arguments(generator)
  execute_process(
    COMMAND "${CMAKE_COMMAND}" ${generator} -DCMAKE_BUILD_TYPE=${CONFIG}
            -S "${folder}/source" -B "${folder}/build"
    TIMEOUT ${TEST_TIMEOUT_SECONDS}
    RESULT_VARIABLE exit_code OUTPUT_VARIABLE output ERROR_VARIABLE output)
  count_check()
  expect_exit_code(discovery_configure_${name} "${exit_code}" ${expected_exit_code} "${output}")
  set(${out_folder} "${folder}/build" PARENT_SCOPE)
  set(${out_output} "${output}" PARENT_SCOPE)
endfunction()

function(run_ctest folder out_exit_code out_output)
  run_ctest_with_arguments("${folder}" exit_code output -C ${CONFIG} ${ARGN})
  set(${out_exit_code} "${exit_code}" PARENT_SCOPE)
  set(${out_output} "${output}" PARENT_SCOPE)
endfunction()

function(run_ctest_with_arguments folder out_exit_code out_output)
  execute_process(
    COMMAND "${discovery_ctest}" ${ARGN}
    WORKING_DIRECTORY "${folder}"
    TIMEOUT ${TEST_TIMEOUT_SECONDS}
    RESULT_VARIABLE exit_code OUTPUT_VARIABLE output ERROR_VARIABLE output)
  string(REPLACE "\r" "" output "${output}")
  set(${out_exit_code} "${exit_code}" PARENT_SCOPE)
  set(${out_output} "${output}" PARENT_SCOPE)
endfunction()

function(expect_match name text regex)
  count_check()
  if(NOT text MATCHES "${regex}")
    report_check_failure(${name} "'${regex}' does not match:\n${text}")
  endif()
endfunction()

function(expect_count name text part expected)
  count_check()
  string(REPLACE "${part}" "" without "${text}")
  string(LENGTH "${text}" length)
  string(LENGTH "${without}" without_length)
  string(LENGTH "${part}" part_length)
  math(EXPR count "(${length} - ${without_length}) / ${part_length}")
  if(NOT count EQUAL expected)
    report_check_failure(${name} "${count} times '${part}', expected ${expected}:\n${text}")
  endif()
endfunction()

set(discovery_executable "${sueve_process_discovery_file}")
set(discovery_named_call
  "TEST_PREFIX pre. TEST_SUFFIX .post TEST_LIST listed_names PROPERTIES LABELS \"named\\;double\" TIMEOUT 60")
set(discovery_plain_call
  "TEST_PREFIX plain. SKIP_EXIT_CODE 0 EXTRA_ARGS --repeat=2 \"--results=plain\\;results.json\" DISCOVERY_EXTRA_ARGS --filter=Discovery.Skips PROPERTIES ENVIRONMENT \"\" LABELS plain")
configure_discovery_project(cases 0 folder output
  "${discovery_named_call}" "${discovery_plain_call}")

run_ctest("${folder}" exit_code output --verbose)
count_check()
expect_exit_code(discovery_runs "${exit_code}" 0 "${output}")
expect_match(discovery_passes "${output}" "pre\\.Discovery\\.Passes\\.post \\.+ +Passed")
expect_match(discovery_skips "${output}" "pre\\.Discovery\\.Skips\\.post \\.+\\*\\*\\*Skipped")
expect_match(discovery_skip_code_off "${output}" "plain\\.Discovery\\.Skips \\.+ +Passed")
expect_match(discovery_special_names "${output}"
  "pre\\.Special\\.With space\\.post .*pre\\.Special\\.With;semicolon\\.post .*pre\\.Special\\.With\\[bracket\\.post .*pre\\.Special\\.With#hash\\.post .*pre\\.Special\\.With\"quote\\.post .*pre\\.Special\\.With\\$dollar\\.post .*pre\\.Special\\.With\\\\slash\\.post .*pre\\.Special\\.With%percent\\.post .*pre\\.Special\\.Dash-colon:\\.post .*pre\\.Special\\.Star\\*\\.post .*pre\\.Special\\.StarX\\.post .*pre\\.Dotted\\.Suite\\.Case\\.post ")
# CTest 4.5 and later leave out ", 0 tests failed" when no test failed.
expect_match(discovery_total "${output}"
  "\n100% tests passed(, 0 tests failed)? out of 15\n")
expect_count(discovery_one_case_each "${output}" "Running 1 test from 1 test suite." 16)
expect_count(discovery_no_other_selection "${output}" "Running 2 tests" 0)
expect_count(discovery_skip_flag "${output}" "--skip-exit-code=77" 14)

run_ctest("${folder}" exit_code output -N -L named)
count_check()
expect_exit_code(discovery_labels "${exit_code}" 0 "${output}")
expect_contains(discovery_labels "${output}" "Total Tests: 14\n")
run_ctest("${folder}" exit_code output -N -L "^double$")
count_check()
expect_contains(discovery_list_value "${output}" "Total Tests: 14\n")
run_ctest("${folder}" exit_code output -N -L "^plain$")
count_check()
expect_contains(discovery_empty_property_value "${output}" "Total Tests: 1\n")
count_check()
if(NOT EXISTS "${folder}/plain;results.json")
  report_check_failure(discovery_argument_semicolon "no file 'plain;results.json' in ${folder}")
endif()

file(STRINGS "${folder}/CMakeCache.txt" discovery_multi_config REGEX "^CMAKE_CONFIGURATION_TYPES:")
if(discovery_multi_config)
  run_ctest_with_arguments("${folder}" exit_code output -N)
  count_check()
  expect_contains(discovery_without_config "${output}" "  Test #1: pre.listed_NOT_BUILT.post\n")
  count_check()
  expect_contains(discovery_without_config_plain "${output}"
    "  Test #2: plain.listed_NOT_BUILT\n\nTotal Tests: 2\n")
  string(TOUPPER "${CONFIG}" discovery_upper_config)
  run_ctest_with_arguments("${folder}" exit_code output -N -C ${discovery_upper_config})
  count_check()
  expect_contains(discovery_config_case "${output}" "Total Tests: 15\n")
endif()

file(GLOB discovery_tests_files "${folder}/listed_sueve_discovery_1_tests-*.cmake")
file(READ "${discovery_tests_files}" discovery_tests_file)
count_check()
expect_contains(discovery_test_list "${discovery_tests_file}"
  "set([[listed_names]] [[pre.Discovery.Passes.post]] [[pre.Discovery.Skips.post]]")
expect_contains(discovery_test_list_semicolon "${discovery_tests_file}"
  "[[pre.Special.With\\;semicolon.post]]")

set(discovery_executable "${folder}/missing/listed.exe")
configure_discovery_project(missing 0 folder output "${discovery_named_call}")
set(discovery_executable "${sueve_process_discovery_file}")
run_ctest("${folder}" exit_code output -N)
count_check()
expect_contains(discovery_not_built "${output}" "  Test #1: pre.listed_NOT_BUILT.post\n\nTotal Tests: 1\n")

configure_discovery_project(imported 1 folder output "DISCOVERY_MODE POST_BUILD")
expect_contains(discovery_imported_needs_pre_test "${output}"
  "sueve_discover_tests: listed is imported and is not built here")

configure_discovery_project(failure 0 folder output "DISCOVERY_EXTRA_ARGS --end-in-list")
run_ctest("${folder}" exit_code output)
count_check()
expect_contains(discovery_failure "${output}"
  "sueve_discover_tests: the executable cannot list its test cases.")
expect_contains(discovery_failure_result "${output}" "  Result: 99\n")
expect_lacks(discovery_failure_runs_nothing "${output}" "Start ")
if(exit_code STREQUAL "0")
  report_check_failure(discovery_failure "ctest passed:\n${output}")
endif()
