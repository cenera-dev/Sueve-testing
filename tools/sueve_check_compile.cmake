cmake_minimum_required(VERSION 3.24)

# Each target of sueve_build_failures must fail to build with its text. The
# normal build, which comes first, proves that the same file compiles without
# the macro of the target.

include("${CMAKE_CURRENT_LIST_DIR}/sueve_check_support.cmake")
load_test_manifest()

# The texts are English. After the normal build, because Ninja reads the
# dependencies of MSVC in the language of the configure step.
set(ENV{LC_ALL} C)
set(ENV{VSLANG} 1033)

function(contains_one_of text parts out)
  set(${out} FALSE PARENT_SCOPE)
  string(REPLACE " || " ";" parts "${parts}")
  foreach(part IN LISTS parts)
    contains("${text}" "${part}" found)
    if(found)
      set(${out} TRUE PARENT_SCOPE)
    endif()
  endforeach()
endfunction()

# Compilers also print the source line of an error, and it can hold the
# expected text.
function(diagnostic_lines text out)
  string(REGEX REPLACE "[];[]" "," text "${text}")
  string(REGEX REPLACE "\n +[0-9]* [|][^\n]*" "" text "\n${text}")
  string(REGEX MATCHALL
    "[^\n]*(error|note|multiple definition|duplicate symbol|undefined reference|Undefined symbol)[^\n]*" lines "${text}")
  list(JOIN lines "\n" lines)
  set(${out} "${lines}" PARENT_SCOPE)
endfunction()

function(check_build_failure target)
  count_check()
  build_sueve(exit_code output --target ${target})
  diagnostic_lines("${output}" messages)
  contains_one_of("${messages}" "${${target}_text}" found)
  if(exit_code STREQUAL "0")
    report_check_failure("${${target}_description}" "it builds, but it must not")
  elseif(NOT found)
    report_check_failure("${${target}_description}" "expected '${${target}_text}'\n${output}")
  endif()
endfunction()

foreach(target IN LISTS sueve_build_failures)
  check_build_failure(${target})
endforeach()
finish_checks(sueve_check_compile)
