set(inventory_base "${sueve_binary_dir}/sueve_process_inventory_base_${CONFIG}.json")
set(inventory_change "${sueve_binary_dir}/sueve_process_inventory_change_${CONFIG}.json")

# A results file with the fields that the tool reads. Each test is
# "<name> <status> <checks> <succeeds>".
function(inventory_text filter out_text)
  set(results "")
  foreach(test IN LISTS ARGN)
    string(REPLACE " " ";" fields "${test}")
    list(GET fields 0 name)
    list(GET fields 1 status)
    list(GET fields 2 checks)
    list(GET fields 3 succeeds)
    list(APPEND results "{\"kind\":\"unit\",\"suite\":\"S\",\"name\":\"${name}\",\"status\":\"${status}\",\"checks\":${checks},\"succeeds\":${succeeds}}")
  endforeach()
  list(JOIN results "," results)
  set(${out_text} "{\"schema\":\"sueve-results/1\",\"state\":\"complete\",\"run\":{\"filter\":\"${filter}\"},\"iterations\":[{\"results\":[${results}]}]}" PARENT_SCOPE)
endfunction()

# check_inventory(<name> <base text> <changed text> EXIT <code> [OUTPUT <exact output>])
# Without OUTPUT, the output must be empty. An empty OUTPUT value gives a
# policy warning (CMP0174) in CMake 3.31 and later.
function(check_inventory name base change)
  cmake_parse_arguments(PARSE_ARGV 3 arg "" "EXIT;OUTPUT" "")
  if(DEFINED arg_UNPARSED_ARGUMENTS OR NOT DEFINED arg_EXIT)
    message(FATAL_ERROR "${name}: ${arg_UNPARSED_ARGUMENTS} EXIT is missing")
  endif()
  count_check()
  file(WRITE "${inventory_base}" "${base}")
  file(WRITE "${inventory_change}" "${change}")
  run_probe("" sueve_inventory_diff exit_code output "${inventory_base}" "${inventory_change}")
  file(REMOVE "${inventory_base}" "${inventory_change}")
  expect_exit_code(${name} "${exit_code}" ${arg_EXIT} "${output}")
  if(NOT output STREQUAL "${arg_OUTPUT}")
    report_check_failure(${name} "expected the output:\n${arg_OUTPUT}\nfound:\n${output}")
  endif()
endfunction()

function(results_of_the_passing_probe out_text)
  run_probe("" sueve_process_passing exit_code output "--results=${inventory_base}")
  set(text "no file")
  if(EXISTS "${inventory_base}")
    file(READ "${inventory_base}" text)
    file(REMOVE "${inventory_base}")
  endif()
  if(NOT exit_code STREQUAL "0" OR NOT text MATCHES "\"checks\":[1-9]")
    message(FATAL_ERROR "no results of sueve_process_passing: ${exit_code}\n${output}\n${text}")
  endif()
  set(${out_text} "${text}" PARENT_SCOPE)
endfunction()

results_of_the_passing_probe(real_results)
check_inventory(inventory_of_a_real_run_is_equal "${real_results}" "${real_results}"
  EXIT 0)

inventory_text("" base "A passed 2 0" "B passed 1 0" "C passed 1 0" "D skipped 0 0")
check_inventory(inventory_without_a_change "${base}" "${base}" EXIT 0)

inventory_text("" change "New passed 1 0" "D skipped 0 0" "C skipped 1 0" "A passed 2 1")
check_inventory(inventory_with_changes "${base}" "${change}" EXIT 1 OUTPUT
  "fewer checks: S.A: 2 before, 1 now\nremoved: S.B\nnew skip: S.C\n")

inventory_text("S.*" filtered "A passed 2 0")
set(incomplete "{\"schema\":\"sueve-results/1\",\"state\":\"incomplete\"}")
check_inventory(inventory_of_other_filters "${base}" "${filtered}" EXIT 3 OUTPUT
  "sueve_inventory_diff: the runs have different filters: '' and 'S.*'\n")
check_inventory(inventory_of_an_incomplete_base "${incomplete}" "${base}" EXIT 3 OUTPUT
  "sueve_inventory_diff: the base results file is incomplete: its run did not end\n")
check_inventory(inventory_of_an_incomplete_change "${base}" "${incomplete}" EXIT 2 OUTPUT
  "sueve_inventory_diff: the changed results file is incomplete: its run did not end\n")

function(check_inventory_arguments name exit expected)
  count_check()
  run_probe("" sueve_inventory_diff exit_code output ${ARGN})
  expect_exit_code(${name} "${exit_code}" ${exit} "${output}")
  expect_contains(${name} "${output}" "${expected}")
endfunction()

check_inventory_arguments(inventory_needs_two_files 2
  "sueve_inventory_diff: usage: sueve_inventory_diff <base results> <changed results>"
  "${inventory_base}")
check_inventory_arguments(inventory_of_a_missing_base 3
  "sueve_inventory_diff: cannot read ${sueve_binary_dir}/none.json"
  "${sueve_binary_dir}/none.json" "${CMAKE_CURRENT_LIST_FILE}")
check_inventory_arguments(inventory_of_a_missing_change 2
  "sueve_inventory_diff: cannot read ${sueve_binary_dir}/none.json"
  "${sueve_binary_dir}/none.json" "${sueve_binary_dir}/none.json")
