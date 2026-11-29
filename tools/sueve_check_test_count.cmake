cmake_minimum_required(VERSION 3.24)

# A run that selects no test exits with 0. So this script compares the tests
# that passed with the test macros in the sources.

include("${CMAKE_CURRENT_LIST_DIR}/sueve_check_support.cmake")
load_test_manifest()

# These folders have no tests of sueve_tests. Other files use them.
set(FOLDERS_WITHOUT_TESTS bootstrap compile process)
set(NAME "[A-Za-z0-9_]+")
set(SPACE "[ \t\n]*")
set(MACRO_ARGUMENTS
  "\\(${SPACE}(${NAME})${SPACE},${SPACE}(${NAME})${SPACE}\\)")

function(names_of_test_macros source out)
  file(READ "${source}" text)
  if(text MATCHES "[^A-Za-z0-9_\"](u8|u|U|L)?R\"")
    message(FATAL_ERROR "${source}: this script cannot read a raw string, or text that looks like one")
  endif()
  # One pass: a comment can hold a quote, and a string can look like a comment.
  string(REGEX REPLACE
    "'\\\\?\"'|\"([^\"\\\\\n]|\\\\.)*\"|//[^\n]*|/\\*([^*]|\\*+[^*/])*\\*+/"
    "" text "${text}")
  string(REGEX MATCHALL "\n[ \t]*(SUEVE_)?TEST(_F)?${MACRO_ARGUMENTS}" macros
    "\n${text}")
  set(names "")
  foreach(macro IN LISTS macros)
    string(REGEX MATCH "${MACRO_ARGUMENTS}" arguments "${macro}")
    list(APPEND names "${CMAKE_MATCH_1}.${CMAKE_MATCH_2}")
  endforeach()
  set(${out} "${names}" PARENT_SCOPE)
endfunction()

# Square brackets and semicolons in the output would break the list of lines.
function(names_of_passed_tests output out)
  string(REPLACE "[       OK ]" "passed:" output "${output}")
  string(REGEX REPLACE "[];[]" "," output "${output}")
  string(REGEX MATCHALL "passed: ${NAME}\\.${NAME}" lines "${output}")
  list(TRANSFORM lines REPLACE "passed: " "")
  set(${out} "${lines}" PARENT_SCOPE)
endfunction()

function(check_tests_of target)
  count_check()
  set(expected "")
  foreach(source IN LISTS ${target}_sources)
    names_of_test_macros("${source}" names)
    list(APPEND expected ${names})
  endforeach()
  run_test_executable(${target} exit_code output --color=never)
  names_of_passed_tests("${output}" passed)
  list(SORT expected)
  list(SORT passed)
  expect_exit_code(${target} "${exit_code}" 0 "${output}")
  if(expected STREQUAL "")
    report_check_failure(${target} "no test macro in its sources")
  elseif(NOT passed STREQUAL expected)
    report_check_failure(${target}
      "tests in the sources: ${expected}\ntests that passed: ${passed}")
  endif()
endfunction()

function(find_files name folder out)
  list(TRANSFORM ARGN PREPEND "${folder}/" OUTPUT_VARIABLE patterns)
  file(GLOB_RECURSE files ${patterns})
  if(NOT files)
    report_check_failure(${name} "no file found: ${folder} can have a glob character")
  endif()
  set(${out} "${files}" PARENT_SCOPE)
endfunction()

# CMake would ignore a file that no CMakeLists.txt lists. A file with tests
# must be in sueve_tests, because another target could build it and not run it.
function(check_all_test_files_are_listed)
  count_check()
  set(test_folder "${sueve_source_dir}/test")
  find_files(test_files "${test_folder}" files *.cpp *.hpp *.cmake)
  foreach(file IN LISTS files)
    cmake_path(RELATIVE_PATH file BASE_DIRECTORY "${test_folder}" OUTPUT_VARIABLE path)
    string(REGEX REPLACE "/.*" "" folder "${path}")
    if(folder IN_LIST FOLDERS_WITHOUT_TESTS)
      set(list sueve_listed_test_files)
    else()
      set(list sueve_tests_sources)
    endif()
    if(file IN_LIST sueve_not_built_files)
      message(STATUS "not built in this configuration: ${file}")
    elseif(NOT file IN_LIST ${list})
      report_check_failure(test_files "${file} is not in ${list}")
    endif()
  endforeach()
endfunction()

check_all_test_files_are_listed()
check_tests_of(sueve_tests)
check_tests_of(sueve_public_tests)
finish_checks(sueve_check_test_count)
