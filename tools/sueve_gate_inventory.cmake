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
# For example a base from before a change of the results format.
set(DIFF_UNUSABLE_BASE 3)
# Only a full pass of Debug keeps its results.
set(COMPARED_CONFIG Debug)

# Only the gate runs this script, after the test count script: that script
# builds the tool and writes the results. The script itself does not build.
include_test_manifest()
if(NOT EXISTS "${sueve_inventory_diff_file}")
  message(FATAL_ERROR "the build has no sueve_inventory_diff: ${sueve_inventory_diff_file}")
endif()

function(run_inventory_diff base change out_exit_code out_output)
  run_tool(exit_code output "${sueve_inventory_diff_file}" "${base}" "${change}")
  set(${out_exit_code} "${exit_code}" PARENT_SCOPE)
  set(${out_output} "${output}" PARENT_SCOPE)
endfunction()

# Each test case is "<name>:<status>:<checks>".
function(write_canary_results file)
  set(results "")
  foreach(test IN LISTS ARGN)
    string(REPLACE ":" ";" fields "${test}")
    list(GET fields 0 name)
    list(GET fields 1 status)
    list(GET fields 2 checks)
    list(APPEND results
      "{\"suite\":\"Canary\",\"name\":\"${name}\",\"status\":\"${status}\",\"checks\":${checks},\"succeeds\":0}")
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
  write_canary_results("${folder}/base.json"
    One:passed:1 Two:passed:1 Three:passed:2 Four:passed:1)
  write_canary_results("${folder}/change.json" One:passed:1 Three:passed:1 Four:skipped:0)
  run_inventory_diff("${folder}/base.json" "${folder}/change.json" exit_code output)
  set(changes "removed: Canary.Two\nfewer checks: Canary.Three: 2 before, 1 now\nnew skip: Canary.Four")
  expect_diff("each kind of change" "${exit_code}" "${output}" ${DIFF_CHANGES} "${changes}")
  record_changes(Canary "${output}" "${folder}/needs_the_user.txt" count)
  file(READ "${folder}/needs_the_user.txt" reasons)
  set(expected "inventory Canary: removed: Canary.Two\n")
  string(APPEND expected "inventory Canary: fewer checks: Canary.Three: 2 before, 1 now\n")
  string(APPEND expected "inventory Canary: new skip: Canary.Four\n")
  if(NOT reasons STREQUAL expected)
    report_check_failure(canary "the reasons for the user are '${reasons}'")
  endif()
  run_inventory_diff("${folder}/base.json" "${folder}/base.json" exit_code output)
  expect_diff("equal files" "${exit_code}" "${output}" ${DIFF_NO_CHANGE} "")
  file(WRITE "${folder}/incomplete.json" "{\"schema\":\"sueve-results/1\",\"state\":\"incomplete\"}")
  run_inventory_diff("${folder}/incomplete.json" "${folder}/base.json" exit_code output)
  expect_diff("an unusable base" "${exit_code}" "${output}" ${DIFF_UNUSABLE_BASE}
    "sueve_inventory_diff: the base results file is incomplete: its run did not end")
  run_inventory_diff("${folder}/base.json" "${folder}/incomplete.json" exit_code output)
  if(exit_code STREQUAL "${DIFF_NO_CHANGE}" OR exit_code STREQUAL "${DIFF_CHANGES}"
     OR exit_code STREQUAL "${DIFF_UNUSABLE_BASE}")
    report_check_failure(canary "an incomplete changed file gives the exit code ${exit_code}")
  endif()
endfunction()

function(compare_with_base target results base_folder)
  if(NOT EXISTS "${base_folder}/${target}.json")
    message(STATUS "note: the base has no results of ${target}, so its test cases are not compared")
    return()
  endif()
  run_inventory_diff("${base_folder}/${target}.json" "${results}" exit_code output)
  if(exit_code STREQUAL "${DIFF_CHANGES}" AND NOT output STREQUAL "")
    record_changes(${target} "${output}" "${GATE_NEEDS_USER_FILE}" count)
    string(REGEX MATCH "^[^\n]*" first "${output}")
    message(STATUS "note: the change needs the user for ${count} test cases of ${target}, the first is '${first}'")
  elseif(exit_code STREQUAL "${DIFF_UNUSABLE_BASE}")
    # The change can cause this, for example with a new results format or
    # filter, and hide a removed test case with it. So the user decides.
    record_changes(${target} "not compared with the base: ${output}" "${GATE_NEEDS_USER_FILE}" count)
    message(STATUS "note: the change needs the user, because the results of the base cannot be compared with ${target}: ${output}")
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
