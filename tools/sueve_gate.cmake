cmake_minimum_required(VERSION 3.29)

#   cmake -DBUILD_DIR=build/vs2026 -DCONFIG=Debug -P tools/sueve_gate.cmake
#
# Each check is a script of its own. It passes only with exit code 0 and with
# the line that the script prints at its end: a script that stops early, or
# that checks nothing, does not print the line.

include("${CMAKE_CURRENT_LIST_DIR}/sueve_gate_output.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/sueve_gate_support.cmake")

set(CHECK_TIMEOUT_SECONDS 1800)

function(fail check text)
  useful_lines("${text}" lines)
  message("${lines}")
  message("sueve gate: FAILED (${check})")
  cmake_language(EXIT 1)
endfunction()

function(run_gate_check name script)
  execute_process(
    COMMAND "${CMAKE_COMMAND}" "-DBUILD_DIR=${BUILD_DIR}" "-DCONFIG=${CONFIG}"
            -P "${GATE_ROOT}/tools/${script}.cmake"
    WORKING_DIRECTORY "${GATE_ROOT}"
    TIMEOUT ${CHECK_TIMEOUT_SECONDS}
    ENCODING UTF-8
    RESULT_VARIABLE exit_code OUTPUT_VARIABLE output ERROR_VARIABLE output)
  if(NOT "${exit_code}" STREQUAL "0")
    fail(${name} "${output}\n${script}: exit code ${exit_code}")
  endif()
  string(REPLACE "\r" "" output "\n${output}")
  string(STRIP "${output}" output)
  if(NOT "\n${output}" MATCHES "\n-- ${script}: ([1-9][0-9]*) [^\n]*no (failures|violations)$")
    fail(${name} "${output}\n${script}: exit code 0, but its last line is not there")
  endif()
  set(count "${CMAKE_MATCH_1}")
  string(REGEX MATCH "[^\n]*$" last_line "${output}")
  set(last_line "${last_line}" PARENT_SCOPE)
  set(summary "${summary}${name} ${count}, " PARENT_SCOPE)
endfunction()

if(NOT "${BUILD_DIR}" STREQUAL "build/vs2026" OR NOT "${CONFIG}" MATCHES "^(Debug|Release)$")
  fail(arguments "pass -DBUILD_DIR=build/vs2026 and -DCONFIG=Debug (or Release)")
endif()
if(NOT "${CMAKE_CURRENT_SOURCE_DIR}" STREQUAL "${GATE_ROOT}")
  fail(arguments "run the gate in the top folder of its own worktree: ${GATE_ROOT}")
endif()
file(MAKE_DIRECTORY "${GATE_WORK_DIR}")
file(LOCK "${GATE_WORK_DIR}/lock" TIMEOUT 0 RESULT_VARIABLE lock_result)
if(NOT lock_result STREQUAL "0")
  fail(arguments "another gate runs in this worktree: ${lock_result}")
endif()

clean_gate_environment()
string(TIMESTAMP start "%s" UTC)
set(summary "")

run_gate_check(tree sueve_gate_tree)
set(first_tree "${last_line}")
run_gate_check(main sueve_gate_main)
run_gate_check(build sueve_gate_build)
run_gate_check(names sueve_check_names)
run_gate_check(clang-format sueve_gate_format)
run_gate_check(clang-tidy sueve_gate_tidy)
run_gate_check(test_count sueve_check_test_count)
run_gate_check(smoke sueve_check_smoke)
run_gate_check(process sueve_check_process)
run_gate_check(compile sueve_check_compile)
run_gate_check(pierzu sueve_gate_pierzu)
set(result "${summary}")
run_gate_check(tree sueve_gate_tree)
if(NOT first_tree STREQUAL last_line)
  fail(tree "a file, HEAD or the base changed while the gate ran: run the gate again")
endif()

string(TIMESTAMP end "%s" UTC)
math(EXPR seconds "${end} - ${start}")
string(REGEX MATCH "tree [0-9a-f]+, base [0-9a-f]+" tree "${last_line}")
message("${CONFIG}, ${tree}: ${result}${seconds} s")
message("sueve gate: PASSED")
