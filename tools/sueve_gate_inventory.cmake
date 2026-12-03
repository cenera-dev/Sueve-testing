cmake_minimum_required(VERSION 3.29)

# Compares the results of the strict runs of the test count script with the
# results that the record of the base keeps: a removed test case, a new skip or
# fewer checks. Such a change can make a failure go away without a fix, so the
# record of the gate sends it to the user, as Pierzu does with a removed test.

include("${CMAKE_CURRENT_LIST_DIR}/sueve_check_support.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/sueve_gate_support.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/sueve_gate_record.cmake")

set(INVENTORY_TARGETS sueve_tests sueve_public_tests)
set(DIFF_NO_CHANGE 0)
set(DIFF_CHANGES 1)
# Only a full pass of Debug keeps its results.
set(COMPARED_CONFIG Debug)

# The test count script built the tool and wrote the results before.
include_test_manifest()
if(NOT EXISTS "${sueve_inventory_diff_file}")
  message(FATAL_ERROR "the build has no sueve_inventory_diff: ${sueve_inventory_diff_file}")
endif()

function(run_inventory_diff base change out_exit_code out_output)
  execute_process(COMMAND "${sueve_inventory_diff_file}" "${base}" "${change}"
    TIMEOUT 300
    ENCODING UTF-8
    RESULT_VARIABLE exit_code OUTPUT_VARIABLE output ERROR_VARIABLE output)
  string(REPLACE "\r" "" output "${output}")
  string(STRIP "${output}" output)
  set(${out_exit_code} "${exit_code}" PARENT_SCOPE)
  set(${out_output} "${output}" PARENT_SCOPE)
endfunction()

function(write_canary_results file)
  set(results "")
  foreach(name IN LISTS ARGN)
    list(APPEND results
      "{\"suite\":\"Canary\",\"name\":\"${name}\",\"status\":\"passed\",\"checks\":1,\"succeeds\":0}")
  endforeach()
  list(JOIN results "," results)
  file(WRITE "${file}"
    "{\"schema\":\"sueve-results/1\",\"state\":\"complete\",\"run\":{\"filter\":\"\"},\"iterations\":[{\"results\":[${results}]}]}")
endfunction()

function(expect_diff name exit_code output expected_exit_code expected_output)
  if(NOT exit_code STREQUAL expected_exit_code OR NOT output STREQUAL expected_output)
    report_check_failure(canary
      "${name}: exit code ${exit_code} and output '${output}', expected ${expected_exit_code} and '${expected_output}'")
  endif()
endfunction()

# Each line of the tool becomes one reason in the record of the gate.
function(record_changes target output file out_count)
  string(REGEX MATCHALL "[^\n]+" lines "${output}")
  list(LENGTH lines count)
  list(TRANSFORM lines PREPEND "inventory ${target}: ")
  list(JOIN lines "\n" lines)
  file(APPEND "${file}" "${lines}\n")
  set(${out_count} ${count} PARENT_SCOPE)
endfunction()

# The comparison and its reasons must be able to appear, also when no test changed.
function(check_canary)
  count_check()
  set(folder "${GATE_WORK_DIR}/canary/inventory")
  file(REMOVE_RECURSE "${folder}")
  write_canary_results("${folder}/base.json" One Two)
  write_canary_results("${folder}/change.json" One)
  run_inventory_diff("${folder}/base.json" "${folder}/change.json" exit_code output)
  expect_diff("a removed test case" "${exit_code}" "${output}" ${DIFF_CHANGES} "removed: Canary.Two")
  record_changes(Canary "${output}" "${folder}/needs_the_user.txt" count)
  file(READ "${folder}/needs_the_user.txt" reasons)
  if(NOT reasons STREQUAL "inventory Canary: removed: Canary.Two\n")
    report_check_failure(canary "the reasons for the user are '${reasons}'")
  endif()
  run_inventory_diff("${folder}/base.json" "${folder}/base.json" exit_code output)
  expect_diff("equal files" "${exit_code}" "${output}" ${DIFF_NO_CHANGE} "")
endfunction()

function(compare_with_base target results base_folder)
  if(NOT EXISTS "${base_folder}/${target}.json")
    message(STATUS "note: the base has no results of ${target}, so its test cases are not compared")
    return()
  endif()
  run_inventory_diff("${base_folder}/${target}.json" "${results}" exit_code output)
  if(exit_code STREQUAL "${DIFF_CHANGES}" AND NOT output STREQUAL "")
    record_changes(${target} "${output}" "${GATE_NEEDS_USER_FILE}" count)
    message(STATUS "note: the change needs the user for ${count} test cases of ${target}")
  elseif(NOT exit_code STREQUAL "${DIFF_NO_CHANGE}")
    report_check_failure(inventory "${target}: exit code ${exit_code}\n${output}")
  endif()
endfunction()

# The record of this commit keeps the results also when the base has none.
function(compare_inventories)
  base_commit(base)
  recorded_results_folder(${base} base_folder)
  string(SUBSTRING "${base}" 0 7 short_base)
  set(compare FALSE)
  if(NOT CONFIG STREQUAL COMPARED_CONFIG)
    message(STATUS "note: only ${COMPARED_CONFIG} compares the test cases with the base")
  elseif(NOT IS_DIRECTORY "${base_folder}")
    message(STATUS "note: the base ${short_base} has no recorded results, so the test cases are not compared")
  else()
    set(compare TRUE)
  endif()
  file(MAKE_DIRECTORY "${GATE_INVENTORY_DIR}")
  foreach(target IN LISTS INVENTORY_TARGETS)
    count_check()
    inventory_results_file(${target} results)
    if(NOT EXISTS "${results}")
      report_check_failure(inventory "${target} wrote no results file: ${results}")
    else()
      file(COPY "${results}" DESTINATION "${GATE_INVENTORY_DIR}")
      if(compare)
        compare_with_base(${target} "${results}" "${base_folder}")
      endif()
    endif()
  endforeach()
endfunction()

check_canary()
compare_inventories()
finish_checks(sueve_gate_inventory)
