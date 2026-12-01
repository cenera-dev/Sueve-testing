cmake_minimum_required(VERSION 3.29)

# The other checks compare the worktree with this copy of main.

include("${CMAKE_CURRENT_LIST_DIR}/sueve_check_support.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/sueve_gate_support.cmake")

find_tool(git git)
run_tool(exit_code top "${git}" rev-parse --show-toplevel)
if(NOT exit_code STREQUAL "0")
  message(FATAL_ERROR "${GATE_ROOT} is not a git worktree\n${top}")
endif()
require_same_folder("${top}" "${GATE_ROOT}")
base_commit(base)

set(archive "${GATE_WORK_DIR}/main.tar")
file(REMOVE_RECURSE "${GATE_MAIN_DIR}")
file(REMOVE "${archive}")
file(MAKE_DIRECTORY "${GATE_MAIN_DIR}")
run_tool(exit_code output "${git}" archive --output "${archive}" ${base})
if(NOT exit_code STREQUAL "0")
  message(FATAL_ERROR "git archive failed\n${output}")
endif()
file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${GATE_MAIN_DIR}")
file(REMOVE "${archive}")
require_file("${GATE_MAIN_DIR}/CMakeLists.txt")
count_check()
finish_checks(sueve_gate_main)
