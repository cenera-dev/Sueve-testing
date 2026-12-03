# Shared by the check scripts. Each script takes the build folder of sueve and
# the configuration:
#   cmake -DBUILD_DIR=build/vs2026 -DCONFIG=Debug -P tools/<script>

set(TEST_TIMEOUT_SECONDS 300)
# Other programs share the memory of the machine. Each build job and each
# clang-tidy process needs much memory. When there is not sufficient memory, the
# machine can reset.
set(PARALLEL_JOBS 2)

# The environment of the user must not change the result of a check.
foreach(variable IN ITEMS SUEVE_FILTER SUEVE_SEED SUEVE_COLOR NO_COLOR)
  unset(ENV{${variable}})
endforeach()

set_property(GLOBAL PROPERTY SUEVE_CHECK_COUNT 0)
set_property(GLOBAL PROPERTY SUEVE_CHECK_FAILURE_COUNT 0)

function(build_sueve out_exit_code out_output)
  execute_process(
    COMMAND "${CMAKE_COMMAND}" --build "${sueve_build_dir}" --config ${CONFIG} --parallel ${PARALLEL_JOBS} ${ARGN}
    RESULT_VARIABLE exit_code OUTPUT_VARIABLE output ERROR_VARIABLE output)
  set(${out_exit_code} "${exit_code}" PARENT_SCOPE)
  set(${out_output} "${output}" PARENT_SCOPE)
endfunction()

function(run_test_executable target out_exit_code out_output)
  execute_process(COMMAND "${${target}_file}" ${ARGN}
    WORKING_DIRECTORY "${sueve_binary_dir}"
    TIMEOUT ${TEST_TIMEOUT_SECONDS}
    ENCODING UTF-8
    RESULT_VARIABLE exit_code OUTPUT_VARIABLE output ERROR_VARIABLE output)
  string(REPLACE "\r" "" output "${output}")
  set(${out_exit_code} "${exit_code}" PARENT_SCOPE)
  set(${out_output} "${output}" PARENT_SCOPE)
endfunction()

# A copied build folder has a manifest that names the folder it came from.
function(require_same_folder actual expected)
  file(REAL_PATH "${actual}" actual)
  file(REAL_PATH "${expected}" expected)
  string(TOLOWER "${actual}" lower_actual)
  string(TOLOWER "${expected}" lower_expected)
  if(NOT lower_actual STREQUAL lower_expected)
    message(FATAL_ERROR "the test manifest of ${actual} belongs to ${expected}")
  endif()
endfunction()

# Macros, so that the manifest variables reach the script.
macro(include_test_manifest)
  if("${BUILD_DIR}" STREQUAL "" OR "${CONFIG}" STREQUAL "")
    message(FATAL_ERROR
      "pass -DBUILD_DIR=<build folder of sueve> and -DCONFIG=<configuration>")
  endif()
  cmake_path(ABSOLUTE_PATH BUILD_DIR NORMALIZE)
  if(NOT EXISTS "${BUILD_DIR}/sueve_test_manifest/${CONFIG}.cmake")
    message(FATAL_ERROR
      "no test manifest for ${CONFIG}: configure ${BUILD_DIR} without errors, with the tests on")
  endif()
  include("${BUILD_DIR}/sueve_test_manifest/${CONFIG}.cmake")
  require_same_folder("${BUILD_DIR}" "${sueve_binary_dir}")
endmacro()

# A check of an old executable proves nothing, so the build comes first. It
# can also write the manifest again.
macro(load_test_manifest)
  include_test_manifest()
  build_sueve(exit_code output)
  if(NOT exit_code STREQUAL "0")
    message(FATAL_ERROR "the build failed\n${output}")
  endif()
  include("${BUILD_DIR}/sueve_test_manifest/${CONFIG}.cmake")
  if(sueve_excluded_from_all)
    message(FATAL_ERROR "the checks cannot build an EXCLUDE_FROM_ALL sueve")
  endif()
endmacro()

# The results of the strict run of a test executable. The gate compares them
# with the results of the base.
function(inventory_results_file target out)
  set(${out} "${sueve_binary_dir}/sueve_inventory/${CONFIG}/${target}.json" PARENT_SCOPE)
endfunction()

function(increment_property name)
  get_property(value GLOBAL PROPERTY ${name})
  math(EXPR value "${value} + 1")
  set_property(GLOBAL PROPERTY ${name} ${value})
endfunction()

function(count_check)
  increment_property(SUEVE_CHECK_COUNT)
endfunction()

function(report_check_failure name text)
  message("FAILED ${name}: ${text}")
  increment_property(SUEVE_CHECK_FAILURE_COUNT)
endfunction()

function(contains text part out)
  string(FIND "${text}" "${part}" position)
  if(position EQUAL -1)
    set(${out} FALSE PARENT_SCOPE)
  else()
    set(${out} TRUE PARENT_SCOPE)
  endif()
endfunction()

function(expect_exit_code name actual expected output)
  if(NOT "${actual}" STREQUAL "${expected}")
    report_check_failure(${name}
      "exit code ${actual}, expected ${expected}\n${output}")
  endif()
endfunction()

function(expect_contains name text part)
  contains("${text}" "${part}" found)
  if(NOT found)
    report_check_failure(${name} "'${part}' is not in:\n${text}")
  endif()
endfunction()

function(expect_lacks name text part)
  contains("${text}" "${part}" found)
  if(found)
    report_check_failure(${name} "'${part}' is in:\n${text}")
  endif()
endfunction()

function(finish_checks script)
  get_property(count GLOBAL PROPERTY SUEVE_CHECK_COUNT)
  get_property(failure_count GLOBAL PROPERTY SUEVE_CHECK_FAILURE_COUNT)
  if(failure_count GREATER 0)
    message(FATAL_ERROR "${script}: ${failure_count} failures in ${count} checks")
  endif()
  if(count EQUAL 0)
    message(FATAL_ERROR "${script}: no check ran")
  endif()
  message(STATUS "${script}: ${count} checks, no failures")
endfunction()
