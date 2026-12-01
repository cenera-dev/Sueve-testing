cmake_minimum_required(VERSION 3.29)

include("${CMAKE_CURRENT_LIST_DIR}/sueve_check_support.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/sueve_gate_support.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/sueve_gate_sources.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/sueve_gate_headers.cmake")

set(CLANG_TIDY_TIMEOUT_SECONDS 900)
set(CLANG_TIDY_LOG_DIR "${GATE_WORK_DIR}/clang_tidy")
set(GROUP_SIZE 8)
# clang-tidy adds these to the checks of .clang-tidy.
set(CLANG_TIDY_CHECKS "")
set(CANARY_ANALYZER_WARNINGS 1)
if("${MODE}" STREQUAL "fast")
  set(CLANG_TIDY_CHECKS "--checks=-clang-analyzer-*")
  set(CANARY_ANALYZER_WARNINGS 0)
endif()
# The folders of HeaderFilterRegex in .clang-tidy: clang-tidy reports nothing
# for a header in another folder.
set(FILTERED_HEADER_REGEX "^(include/sueve|src/include|test)/")

find_llvm_tool(clang-tidy clang_tidy)

function(clang_tidy_log source out)
  string(SHA256 id "${source}")
  set(${out} "${CLANG_TIDY_LOG_DIR}/${id}" PARENT_SCOPE)
endfunction()

# One clang-tidy process for each source. A pipeline of CMake runs its stages
# at the same time, and each stage keeps its output in a file of its own.
function(run_clang_tidy sources)
  set(stages "")
  foreach(source IN LISTS sources)
    clang_tidy_log("${source}" log)
    definitions_of("${source}" definitions)
    string(REPLACE ";" "\\;" definitions "${definitions}")
    list(APPEND stages COMMAND "${CMAKE_COMMAND}"
      "-DCLANG_TIDY=${clang_tidy}" "-DROOT=${GATE_ROOT}" "-DSOURCE=${source}"
      "-DDEFINITIONS=${definitions}" "-DCHECKS=${CLANG_TIDY_CHECKS}"
      "-DLOG=${log}" "-DSECONDS=${CLANG_TIDY_TIMEOUT_SECONDS}"
      -P "${GATE_ROOT}/tools/sueve_gate_tidy_file.cmake")
  endforeach()
  execute_process(${stages} OUTPUT_VARIABLE output ERROR_VARIABLE output)
endfunction()

function(run_clang_tidy_in_groups sources)
  cmake_host_system_information(RESULT cores QUERY NUMBER_OF_PHYSICAL_CORES)
  if(cores GREATER GROUP_SIZE)
    set(cores ${GROUP_SIZE})
  endif()
  list(REMOVE_ITEM sources "")
  while(sources)
    list(SUBLIST sources 0 ${cores} group)
    list(REMOVE_ITEM sources ${group})
    run_clang_tidy("${group}")
  endwhile()
endfunction()

function(clang_tidy_result source out_exit_code out_output out_includes)
  clang_tidy_log("${source}" log)
  foreach(extension IN ITEMS exit out err)
    if(EXISTS "${log}.${extension}")
      file(READ "${log}.${extension}" ${extension})
    else()
      set(${extension} "${source}: no ${extension} file, so clang-tidy did not end\n")
    endif()
    string(REPLACE "\r" "" ${extension} "${${extension}}")
    string(REGEX REPLACE "\\\\+" "/" ${extension} "${${extension}}")
  endforeach()
  set(${out_exit_code} "${exit}" PARENT_SCOPE)
  set(${out_output} "${out}" PARENT_SCOPE)
  set(${out_includes} "${err}" PARENT_SCOPE)
endfunction()

# Each line is "<path>:<line>:<column>: error: <text>" or one of its notes. A
# line of code, which clang-tidy prints with "|", can look the same.
function(located_lines_of output out)
  string(REPLACE "${GATE_ROOT}/" "" output "${output}")
  string(REPLACE "[" "(" output "${output}")
  string(REPLACE "]" ")" output "${output}")
  string(REPLACE ";" "," output "${output}")
  string(REGEX MATCHALL
    "\n(note: [(]skipping|[^ \n|][^\n|]*:[0-9]+:[0-9]+: (fatal error|error|warning|note): )[^\n]*"
    lines "\n${output}")
  list(TRANSFORM lines REPLACE "^\n" "")
  set(${out} "${lines}" PARENT_SCOPE)
endfunction()

# An #include can spell a path with ".." or in another case.
function(full_lower_path path out)
  cmake_path(ABSOLUTE_PATH path BASE_DIRECTORY "${GATE_ROOT}" NORMALIZE)
  string(TOLOWER "${path}" path)
  set(${out} "${path}" PARENT_SCOPE)
endfunction()

# An unknown path counts as a changed file.
function(is_in_changed_file line changed_files out)
  string(REGEX REPLACE ":[0-9]+:[0-9]+: .*" "" file "${line}")
  full_lower_path("${file}" file)
  list(TRANSFORM changed_files PREPEND "${GATE_ROOT}/")
  string(TOLOWER "${changed_files}" changed_files)
  if(file IN_LIST changed_files OR NOT EXISTS "${file}")
    set(${out} TRUE PARENT_SCOPE)
  else()
    set(${out} FALSE PARENT_SCOPE)
  endif()
endfunction()

# The first line is the place of use, and the cause can be in a note: a macro,
# or a step of the analyzer. clang shortens a long macro note with a note that
# has no position: the cause can be in a file that it left out.
function(sort_diagnostics output changed_files out_failures out_others)
  located_lines_of("${output}" lines)
  set(failures "")
  set(others "")
  set(diagnostic "")
  foreach(line IN LISTS lines)
    if(NOT line MATCHES "(^|:[0-9]+:[0-9]+: )note: ")
      set(diagnostic "${line}")
      list(APPEND others "${diagnostic}")
    elseif(NOT line MATCHES "expanded from macro|^note: " AND NOT diagnostic MATCHES "clang-analyzer-")
      continue()
    endif()
    is_in_changed_file("${line}" "${changed_files}" changed)
    if(changed OR line MATCHES "^note: |clang-diagnostic-error")
      list(APPEND failures "${diagnostic}")
      list(REMOVE_ITEM others "${diagnostic}")
    endif()
  endforeach()
  list(REMOVE_DUPLICATES failures)
  set(${out_failures} "${failures}" PARENT_SCOPE)
  set(${out_others} "${others}" PARENT_SCOPE)
endfunction()

# Code that does not compile always counts, because clang-tidy does not check
# all of it.
function(check_source source changed_files)
  count_check()
  clang_tidy_result("${source}" exit_code output includes)
  sort_diagnostics("${output}" "${changed_files}" failures others)
  if(NOT exit_code MATCHES "^[01]$"
     OR (exit_code EQUAL 1 AND "${failures}${others}" STREQUAL "")
     OR "\n${output}\n${includes}" MATCHES
        "\nError while processing|\nerror: ")
    string(REGEX REPLACE "(^|\n)[.]+ [^\n]*" "" errors "${includes}")
    report_check_failure("${source}"
      "clang-tidy did not process it, exit code ${exit_code}\n${output}\n${errors}")
    return()
  endif()
  foreach(failure IN LISTS failures)
    report_check_failure("${source}" "clang-tidy\n${failure}")
  endforeach()
  set_property(GLOBAL APPEND PROPERTY SUEVE_OTHER_WARNINGS ${others})
endfunction()

function(was_header_read header sources out)
  set(${out} FALSE PARENT_SCOPE)
  full_lower_path("${header}" expected)
  cmake_path(GET expected FILENAME name)
  foreach(source IN LISTS sources)
    clang_tidy_result("${source}" exit_code output includes)
    string(TOLOWER "${includes}" includes)
    string(REGEX MATCHALL "[^\n]*/${name}\n" lines "${includes}")
    foreach(line IN LISTS lines)
      string(REGEX REPLACE "^[.]+ |\n" "" path "${line}")
      full_lower_path("${path}" path)
      if(path STREQUAL expected)
        set(${out} TRUE PARENT_SCOPE)
        return()
      endif()
    endforeach()
  endforeach()
endfunction()

# An #include in an inactive branch does not count: clang must have read it.
# If it did not, one group of other sources that include the header gets a try:
# all of them could take longer than the time limit of the gate.
function(read_header header sources all_sources out)
  set(${out} "${sources}" PARENT_SCOPE)
  was_header_read("${header}" "${sources}" was_read)
  if(was_read)
    return()
  endif()
  other_sources_with("${header}" "${sources}" "${all_sources}" candidates)
  run_clang_tidy_in_groups("${candidates}")
  foreach(source IN LISTS candidates)
    was_header_read("${header}" "${source}" was_read)
    if(was_read)
      set(${out} "${sources};${source}" PARENT_SCOPE)
      return()
    endif()
  endforeach()
  report_check_failure("${header}"
    "clang-tidy did not read this header: include it in an active branch of a .cpp")
endfunction()

function(other_sources_with header sources all_sources out)
  sort_by_size("${all_sources}" all_sources)
  list(REMOVE_ITEM all_sources "" ${sources})
  set(candidates "")
  foreach(source IN LISTS all_sources)
    all_included_files("${source}" included)
    if(header IN_LIST included)
      list(APPEND candidates "${source}")
    endif()
  endforeach()
  if(candidates)
    list(SUBLIST candidates 0 ${GROUP_SIZE} candidates)
  endif()
  set(${out} "${candidates}" PARENT_SCOPE)
endfunction()

function(note_code_of_cl_options sources)
  set(hidden "")
  foreach(source IN LISTS sources)
    has_cl_only_definition("${source}" has_definition)
    if(has_definition)
      string(APPEND hidden " ${source}")
    endif()
  endforeach()
  if(NOT hidden STREQUAL "")
    message(STATUS "note: not the code for options of cl in${hidden}")
  endif()
endfunction()

function(note_other_warnings)
  get_property(warnings GLOBAL PROPERTY SUEVE_OTHER_WARNINGS)
  list(REMOVE_DUPLICATES warnings)
  list(LENGTH warnings count)
  if(count GREATER 0)
    list(GET warnings 0 first)
    string(REGEX REPLACE ": .*" "" first "${first}")
    message(STATUS "note: ${count} warnings in unchanged files, the first at ${first}")
  endif()
endfunction()

function(check_header_folder header)
  count_check()
  if(NOT header MATCHES "${FILTERED_HEADER_REGEX}")
    report_check_failure("${header}" "it is not in a folder of HeaderFilterRegex")
  endif()
endfunction()

# The gate does not look at these files, so a target must not compile them.
function(check_no_source_is_hidden sources)
  count_check()
  list(FILTER sources EXCLUDE REGEX "^build/vs2026/")
  foreach(source IN LISTS sources)
    string(REGEX REPLACE "/.*" "" folder "${source}")
    if(IS_ABSOLUTE "${source}" OR folder MATCHES "${GATE_IGNORED_FOLDERS}")
      report_check_failure("${source}" "the build compiles it, but the gate does not check it")
    endif()
  endforeach()
endfunction()

# The check must be able to fail in a source and in a header, also when no file
# changed.
set(CANARY build/vs2026/sueve_gate/canary/test/test_tidy.cpp)
set(CANARY_HEADER build/vs2026/sueve_gate/canary/test/test_tidy.hpp)
set(CANARY_MACRO build/vs2026/sueve_gate/canary/test/test_tidy_macro.hpp)
function(write_canary)
  file(WRITE "${GATE_ROOT}/${CANARY_HEADER}" "inline int BadNameInHeader() { return 1; }\n")
  file(WRITE "${GATE_ROOT}/${CANARY_MACRO}"
    "#define BAD_WRITE() do { int* bad = nullptr; *bad = 1; } while (false)\n\
#define HALF_1() (1 / 2)\n\
#define HALF_2() HALF_1()\n#define HALF_3() HALF_2()\n#define HALF_4() HALF_3()\n\
#define HALF_5() HALF_4()\n#define HALF_6() HALF_5()\n#define HALF_7() HALF_6()\n\
#define HALF_8() HALF_7()\n#define HALF() HALF_8()\n")
  string(CONCAT code
    "#include \"../test/test_tidy.hpp\"\n#include \"test_tidy_macro.hpp\"\n"
    "int BadNameInSource() { return BadNameInHeader(); }\n"
    "void bad_write() { BAD_WRITE(); }\n"
    "double half() { return HALF(); }\n")
  file(WRITE "${GATE_ROOT}/${CANARY}" "${code}")
endfunction()

# One warning must be a failure when its file is the only one that changed.
function(expect_canary_failure file text output)
  sort_diagnostics("${output}" "${file}" failures others)
  expect_contains(canary "${failures}" "${text}")
endfunction()

function(check_canary)
  count_check()
  clang_tidy_result("${CANARY}" exit_code output includes)
  expect_canary_failure(${CANARY} "'BadNameInSource'" "${output}")
  expect_canary_failure(${CANARY_HEADER} "'BadNameInHeader'" "${output}")
  if(CANARY_ANALYZER_WARNINGS EQUAL 1)
    expect_canary_failure(${CANARY_MACRO} "clang-analyzer-core.NullDereference" "${output}")
  endif()
  expect_canary_failure(CMakeLists.txt "bugprone-integer-division" "${output}")
  sort_diagnostics("${output}" "CMakeLists.txt" failures others)
  list(LENGTH failures failure_count)
  list(LENGTH others other_count)
  math(EXPR expected_count "2 + ${CANARY_ANALYZER_WARNINGS}")
  if(NOT failure_count EQUAL 1 OR NOT other_count EQUAL expected_count)
    report_check_failure(canary
      "1 failure and ${expected_count} notes expected: ${failures} / ${others}")
  endif()
  if(exit_code STREQUAL "0")
    report_check_failure(canary "clang-tidy accepts a file with an error")
  endif()
endfunction()

file(REMOVE_RECURSE "${CLANG_TIDY_LOG_DIR}")
file(MAKE_DIRECTORY "${CLANG_TIDY_LOG_DIR}")
write_canary()
include("${GATE_ROOT}/${BUILD_DIR}/sueve_test_manifest/${CONFIG}.cmake")
load_built_sources("${sueve_build_failures}" ${CONFIG} built_sources)
check_no_source_is_hidden("${built_sources}")

changed_cpp_files(changed_files)
set(headers "${changed_files}")
list(FILTER headers INCLUDE REGEX "${GATE_HEADER_REGEX}")
set(sources "${changed_files}")
list(FILTER sources EXCLUDE REGEX "${GATE_HEADER_REGEX}")
cover_headers("${sources}" "${headers}" "${built_sources}" sources)
run_clang_tidy_in_groups("${CANARY};${sources}")
check_canary()
foreach(header IN LISTS headers)
  check_header_folder("${header}")
  read_header("${header}" "${sources}" "${built_sources}" sources)
endforeach()
foreach(source IN LISTS sources)
  check_source("${source}" "${changed_files}")
endforeach()
note_code_of_cl_options("${sources}")
note_other_warnings()
finish_checks(sueve_gate_tidy)
