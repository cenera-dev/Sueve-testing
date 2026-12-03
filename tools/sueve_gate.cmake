cmake_minimum_required(VERSION 3.29)

#   cmake -DBUILD_DIR=build/vs2026 -DCONFIG=Debug -P tools/sueve_gate.cmake
#   cmake -DBUILD_DIR=build/vs2026 -DCONFIG=Debug -DMODE=fast -P tools/sueve_gate.cmake
#   cmake -DBUILD_DIR=build/vs2026 -DCONFIG=Debug -DPIERZU=OFF -P tools/sueve_gate.cmake
#
# PIERZU=OFF is only for CI, which has no Pierzu. Such a run writes no record,
# and its last line is not the line of a full pass.
#
# The fast mode is for each commit. It does not run the analyzer of clang-tidy,
# the compile script and Pierzu, and its last line says that it is fast.
#
# Each check is a script of its own. It passes only with exit code 0 and with
# the line that the script prints at its end: a script that stops early, or
# that checks nothing, does not print the line.

include("${CMAKE_CURRENT_LIST_DIR}/sueve_gate_output.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/sueve_gate_support.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/sueve_gate_record.cmake")

set(CHECK_TIMEOUT_SECONDS 1800)
set(LOG_DIR "${GATE_WORK_DIR}/logs")

function(fail check text)
  useful_lines("${text}" lines)
  message("${lines}")
  message("sueve gate: FAILED (${check})")
  cmake_language(EXIT 1)
endfunction()

# Each argument is a list of scripts. The lists run at the same time.
function(run_scripts)
  set(stages "")
  foreach(scripts IN LISTS ARGN)
    string(REPLACE "+" "\\;" scripts "${scripts}")
    list(APPEND stages COMMAND "${CMAKE_COMMAND}"
      "-DBUILD_DIR=${BUILD_DIR}" "-DCONFIG=${CONFIG}" "-DMODE=${MODE}" "-DSCRIPTS=${scripts}"
      "-DLOG_DIR=${LOG_DIR}" "-DSECONDS=${CHECK_TIMEOUT_SECONDS}"
      -P "${GATE_ROOT}/tools/sueve_gate_stage.cmake")
  endforeach()
  execute_process(${stages} WORKING_DIRECTORY "${GATE_ROOT}" OUTPUT_QUIET ERROR_QUIET)
endfunction()

function(read_log file out)
  set(text "")
  if(EXISTS "${LOG_DIR}/${file}")
    file(READ "${LOG_DIR}/${file}" text)
  endif()
  string(REPLACE "\r" "" text "${text}")
  set(${out} "${text}" PARENT_SCOPE)
endfunction()

function(require_passed name script)
  read_log(${script}.out output)
  read_log(${script}.exit exit_code)
  file(REMOVE "${LOG_DIR}/${script}.out" "${LOG_DIR}/${script}.exit")
  if(exit_code STREQUAL "")
    fail(${name} "${output}\n${script} did not run to its end")
  elseif(NOT exit_code STREQUAL "0")
    fail(${name} "${output}\n${script}: exit code ${exit_code}")
  endif()
  string(STRIP "${output}" output)
  if(NOT "\n${output}" MATCHES "\n-- ${script}: ([1-9][0-9]*) [^\n]*no (failures|violations)$")
    fail(${name} "${output}\n${script}: exit code 0, but its last line is not there")
  endif()
  set(count "${CMAKE_MATCH_1}")
  set(note "")
  string(REGEX MATCHALL "\n-- note: [^\n]*" notes "\n${output}")
  list(TRANSFORM notes REPLACE "\n-- note: " "")
  list(JOIN notes ", " notes)
  if(NOT notes STREQUAL "")
    set(note " (${notes})")
  endif()
  string(REGEX MATCH "[^\n]*$" last_line "${output}")
  set(last_line "${last_line}" PARENT_SCOPE)
  set(summary "${summary}${name} ${count}${note}, " PARENT_SCOPE)
endfunction()

macro(run_check name script)
  run_scripts(${script})
  require_passed(${name} ${script})
endmacro()

if(NOT "${BUILD_DIR}" STREQUAL "build/vs2026" OR NOT "${CONFIG}" MATCHES "^(Debug|Release)$")
  fail(arguments "pass -DBUILD_DIR=build/vs2026 and -DCONFIG=Debug (or Release)")
endif()
if(NOT DEFINED MODE)
  set(MODE full)
endif()
if(NOT "${MODE}" MATCHES "^(full|fast)$")
  fail(arguments "MODE is '${MODE}': pass -DMODE=fast, or no MODE for all checks")
endif()
if(DEFINED PIERZU AND NOT ("${PIERZU}" STREQUAL "OFF" AND MODE STREQUAL "full"
                            AND "$ENV{CI}" STREQUAL "true"))
  fail(arguments "PIERZU is '${PIERZU}': only CI (CI=true) passes -DPIERZU=OFF, in the full mode")
endif()
mode_of_the_run("${MODE}" "${PIERZU}" run_mode)
if(NOT "${CMAKE_CURRENT_SOURCE_DIR}" STREQUAL "${GATE_ROOT}")
  fail(arguments "run the gate in the top folder of its own worktree: ${GATE_ROOT}")
endif()
file(MAKE_DIRECTORY "${GATE_WORK_DIR}")
file(LOCK "${GATE_WORK_DIR}/lock" TIMEOUT 0 RESULT_VARIABLE lock_result)
if(NOT lock_result STREQUAL "0")
  fail(arguments "another gate runs in this worktree: ${lock_result}")
endif()
file(REMOVE_RECURSE "${LOG_DIR}")
file(MAKE_DIRECTORY "${LOG_DIR}")

clean_gate_environment()
string(TIMESTAMP start "%s" UTC)
set(summary "")

run_check(tree sueve_gate_tree)
commit_of(HEAD first_commit)
remove_record("${run_mode}" "${CONFIG}" "${first_commit}")
set(first_tree "${last_line}")
run_check(main sueve_gate_main)
run_check(build sueve_gate_build)
run_check(names sueve_check_names)
run_check(clang-format sueve_gate_format)
# clang-tidy only reads, so it runs beside the test scripts. The scripts use one
# build folder, so they run one after the other. The inventory reads the results
# of the test count script.
set(scripts sueve_check_test_count+sueve_gate_inventory+sueve_check_smoke+sueve_check_process)
if(NOT MODE STREQUAL "fast")
  string(APPEND scripts +sueve_check_compile)
endif()
run_scripts(sueve_gate_tidy ${scripts})
require_passed(clang-tidy sueve_gate_tidy)
require_passed(test_count sueve_check_test_count)
require_passed(inventory sueve_gate_inventory)
require_passed(smoke sueve_check_smoke)
require_passed(process sueve_check_process)
set(passed "PASSED (fast)")
if(NOT MODE STREQUAL "fast")
  require_passed(compile sueve_check_compile)
  if(PIERZU STREQUAL "OFF")
    message("pierzu: skipped (CI)")
    set(passed "PASSED (CI, without pierzu)")
  else()
    run_check(pierzu sueve_gate_pierzu)
    set(passed "PASSED")
  endif()
endif()
set(result "${summary}")
run_check(tree sueve_gate_tree)
if(NOT first_tree STREQUAL last_line)
  fail(tree "a file, HEAD or the base changed while the gate ran: run the gate again")
endif()

string(TIMESTAMP end "%s" UTC)
math(EXPR seconds "${end} - ${start}")
string(REGEX MATCH "tree [0-9a-f]+, base [0-9a-f]+" tree "${last_line}")
message("${CONFIG}, ${run_mode}, ${tree}: ${result}${seconds} s")
record_pass("${run_mode}" "${CONFIG}" "${first_commit}")
message("sueve gate: ${passed}")
