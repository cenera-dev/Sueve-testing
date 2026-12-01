cmake_minimum_required(VERSION 3.29)

# A fresh cache and a clean build. The cache can hold other flags, a compiler
# reports a warning only when it compiles the file, and an incremental link of
# sueve.lib can fail after a rebase (LNK1235).

include("${CMAKE_CURRENT_LIST_DIR}/sueve_check_support.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/sueve_gate_support.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/sueve_gate_sources.cmake")

function(require_no_problem name exit_code output)
  count_check()
  if(NOT exit_code STREQUAL "0" OR output MATCHES ": warning[ :]|CMake ([A-Za-z]+ )?Warning")
    message("${output}")
    message(FATAL_ERROR "${name}: exit code ${exit_code}, expected 0 without warnings")
  endif()
endfunction()

cmake_path(GET BUILD_DIR FILENAME preset)
ask_for_built_sources()
run_tool(exit_code output "${CMAKE_COMMAND}" --fresh --preset ${preset})
require_no_problem(configure "${exit_code}" "${output}")

include("${GATE_ROOT}/${BUILD_DIR}/sueve_test_manifest/${CONFIG}.cmake")
require_same_folder("${GATE_ROOT}/${BUILD_DIR}" "${sueve_binary_dir}")
require_same_folder("${GATE_ROOT}" "${sueve_source_dir}")
string(TIMESTAMP start "%s" UTC)
build_sueve(exit_code output --clean-first -- -nologo -warnAsError)
require_no_problem(build "${exit_code}" "${output}")

list(REMOVE_ITEM sueve_test_executables ${sueve_build_failures})
foreach(target IN LISTS sueve_test_executables)
  count_check()
  require_file("${${target}_file}")
  file(TIMESTAMP "${${target}_file}" time "%s" UTC)
  if(time LESS start)
    report_check_failure(${target} "the build did not make its executable")
  endif()
endforeach()
finish_checks(sueve_gate_build)
