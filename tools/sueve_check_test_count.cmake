cmake_minimum_required(VERSION 3.24)

# A run that selects no test exits with 0. So this script compares the tests
# that passed with the test macros in the sources. It also compares the test
# files and the .cpp files of src/ on disk with the lists of the CMake targets.

include("${CMAKE_CURRENT_LIST_DIR}/sueve_check_support.cmake")
load_test_manifest()

# These folders have no tests of sueve_tests. Other files use them.
set(FOLDERS_WITHOUT_TESTS bootstrap compile process)
set(NAME "[A-Za-z0-9_]+")
set(SPACE "[ \t\n]*")
set(TEST_MACRO "(SUEVE_)?(TEST|TEST_F|TEST_P|TYPED_TEST|BENCHMARK|PROPERTY)")
# After the names, PROPERTY has the parameters of its body.
set(MACRO_ARGUMENTS
  "\\(${SPACE}(${NAME})${SPACE},${SPACE}(${NAME})${SPACE}[,)]")

function(names_of_test_macros source out)
  file(READ "${source}" text)
  if(text MATCHES "[^A-Za-z0-9_\"](u8|u|U|L)?R\"")
    message(FATAL_ERROR "${source}: this script cannot read a raw string, or text that looks like one")
  endif()
  # One pass: a comment can hold a quote, and a string can look like a comment.
  string(REGEX REPLACE
    "'\\\\?\"'|\"([^\"\\\\\n]|\\\\.)*\"|//[^\n]*|/\\*([^*]|\\*+[^*/])*\\*+/"
    "" text "${text}")
  string(REGEX MATCHALL "\n[ \t]*${TEST_MACRO}${MACRO_ARGUMENTS}" macros
    "\n${text}")
  set(names "")
  foreach(macro IN LISTS macros)
    string(REGEX MATCH "${MACRO_ARGUMENTS}" arguments "${macro}")
    list(APPEND names "${CMAKE_MATCH_1}.${CMAKE_MATCH_2}")
  endforeach()
  set(${out} "${names}" PARENT_SCOPE)
endfunction()

# Square brackets and semicolons in the output would break the list of lines.
# A TEST_P passes once for each value as Prefix/Fixture.Name/index, and a
# TYPED_TEST once for each type as Fixture/index.Name; the sources have each
# once as Fixture.Name.
function(names_of_passed_tests output out)
  string(REPLACE "[       OK ]" "passed:" output "${output}")
  string(REGEX REPLACE "[];[]" "," output "${output}")
  string(REGEX MATCHALL
    "passed: (${NAME}/${NAME}\\.${NAME}/[0-9]+|${NAME}/[0-9]+\\.${NAME}|${NAME}\\.${NAME})"
    lines "${output}")
  list(TRANSFORM lines REPLACE "^passed: " "")
  list(TRANSFORM lines REPLACE "^(${NAME})/[0-9]+\\." "\\1.")
  list(TRANSFORM lines REPLACE "^${NAME}/(${NAME}\\.${NAME})/[0-9]+$" "\\1")
  list(REMOVE_DUPLICATES lines)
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

# The run of the gate: a test case without a check, a skip or no match fails
# it. The agent reporter keeps the output of a failure short.
set(PASSED_STRICT_SUMMARY
  "\nsueve: [1-9][0-9]* passed, 0 failed, 0 skipped, exit 0, gate PASSED\n$")

function(check_strict_run_of target)
  count_check()
  inventory_results_file(${target} results)
  cmake_path(GET results PARENT_PATH folder)
  file(MAKE_DIRECTORY "${folder}")
  file(REMOVE "${results}")
  run_test_executable(${target} exit_code output --reporter=agent --strict
    "--results=${results}")
  expect_exit_code(${target}_strict "${exit_code}" 0 "${output}")
  if(NOT "\n${output}" MATCHES "${PASSED_STRICT_SUMMARY}")
    report_check_failure(${target}_strict
      "the last line is not a passed strict run:\n${output}")
  endif()
  if(NOT EXISTS "${results}")
    report_check_failure(${target}_strict "the run wrote no results file ${results}")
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

function(module_files property out)
  set(all_files "")
  foreach(module IN LISTS sueve_modules)
    foreach(file IN LISTS ${module}_${property})
      cmake_path(ABSOLUTE_PATH file BASE_DIRECTORY "${${module}_SOURCE_DIR}" NORMALIZE)
      list(APPEND all_files "${file}")
    endforeach()
  endforeach()
  set(${out} "${all_files}" PARENT_SCOPE)
endfunction()

# Only these folders have sources that the other platform builds.
set(SUEVE_WINDOWS_SOURCES_FOLDER src/host/windows)
set(SUEVE_NON_WINDOWS_SOURCES_FOLDER src/host/std)

function(check_other_platform_source file built_files)
  set(folder "${sueve_source_dir}/${${sueve_other_platform_property}_FOLDER}")
  cmake_path(IS_PREFIX folder "${file}" NORMALIZE in_folder)
  if(NOT in_folder)
    report_check_failure(sources
      "${file} is in ${sueve_other_platform_property}, but it is not in ${folder}")
  elseif(NOT EXISTS "${file}")
    report_check_failure(sources "${file} does not exist")
  elseif(file IN_LIST built_files)
    report_check_failure(sources "${file} is also a source of this platform")
  endif()
endfunction()

function(check_platform_sources)
  count_check()
  module_files(SOURCES built_files)
  module_files(${sueve_platform_property} platform_files)
  module_files(${sueve_other_platform_property} other_platform_files)
  foreach(file IN LISTS platform_files)
    if(NOT file IN_LIST built_files)
      report_check_failure(sources "${sueve_platform_property} has ${file}, but no module builds it")
    endif()
  endforeach()
  foreach(file IN LISTS other_platform_files)
    message(STATUS "built on another platform: ${file}")
    check_other_platform_source("${file}" "${built_files}")
  endforeach()
endfunction()

# A source that no module lists is not compiled, so its static_assert checks
# do not run, and no error shows it.
function(check_all_sources_are_listed)
  count_check()
  module_files(SOURCES built_files)
  module_files(${sueve_other_platform_property} other_platform_files)
  find_files(sources "${sueve_source_dir}/src" files *.cpp)
  foreach(file IN LISTS files)
    if(NOT file IN_LIST built_files AND NOT file IN_LIST other_platform_files)
      report_check_failure(sources "no module builds ${file} in this configuration")
    endif()
  endforeach()
endfunction()

check_all_sources_are_listed()
check_platform_sources()
check_all_test_files_are_listed()
check_tests_of(sueve_tests)
check_tests_of(sueve_public_tests)
check_strict_run_of(sueve_tests)
check_strict_run_of(sueve_public_tests)
finish_checks(sueve_check_test_count)
