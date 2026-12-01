cmake_minimum_required(VERSION 3.29)

include("${CMAKE_CURRENT_LIST_DIR}/sueve_check_support.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/sueve_gate_support.cmake")

find_llvm_tool(clang-format clang_format)

function(run_clang_format file out_exit_code out_output)
  count_check()
  run_tool(exit_code output "${clang_format}" --dry-run --Werror
    "--style=file:${GATE_ROOT}/.clang-format" "${file}")
  set(${out_exit_code} "${exit_code}" PARENT_SCOPE)
  set(${out_output} "${output}" PARENT_SCOPE)
endfunction()

# The check must be able to fail, also when no file changed.
function(check_canary)
  file(WRITE "${GATE_CANARY_DIR}/test_format.cpp" "int  value ;\n")
  run_clang_format("${GATE_CANARY_DIR}/test_format.cpp" exit_code output)
  if(exit_code STREQUAL "0" OR NOT output MATCHES "clang-format-violations")
    report_check_failure(canary "clang-format accepts a file with an error\n${output}")
  endif()
endfunction()

# clang-format skips the files of .clang-format-ignore without a message.
function(refuse_ignore_files)
  tree_files(files)
  list(FILTER files INCLUDE REGEX "(^|/)[.]clang-format-ignore$")
  foreach(file IN LISTS files)
    report_check_failure(ignore "${file} hides files from clang-format")
  endforeach()
endfunction()

# The comment turns the check off for the code after it.
function(refuse_format_off file)
  file(STRINGS "${GATE_ROOT}/${file}" lines REGEX "clang-format[ \t]+off" ENCODING UTF-8)
  if(NOT "${lines}" STREQUAL "")
    report_check_failure("${file}" "'clang-format off' hides code from clang-format")
  endif()
endfunction()

check_canary()
refuse_ignore_files()
changed_cpp_files(files)
foreach(file IN LISTS files)
  run_clang_format("${GATE_ROOT}/${file}" exit_code output)
  expect_exit_code("${file}" "${exit_code}" 0 "${output}")
  refuse_format_off("${file}")
endforeach()
finish_checks(sueve_gate_format)
