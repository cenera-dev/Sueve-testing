check_process(property_passes PROBE sueve_process_property EXIT 0
  CONTAINS "Note: seed = 7\n[==========] Running 1 test"
  ARGUMENTS --filter=ProcessPasses.* --seed=7)
check_process(property_with_a_random_seed PROBE sueve_process_property EXIT 0
  CONTAINS "Note: seed = " LACKS "Note: seed = 0\n" ARGUMENTS --filter=ProcessPasses.*)
check_process(property_gives_up PROBE sueve_process_property EXIT 1
  CONTAINS "error: The property gave up: too many discarded cases.\n"
  ARGUMENTS --filter=ProcessGivesUp.*)
check_process(property_cases_of_zero PROBE sueve_process_property EXIT 2
  CONTAINS "'0' for --property-cases: " LACKS "[ RUN      ]" ARGUMENTS --property-cases=0)

set(FALSIFIED_REGEX
  "Property falsified after [0-9]+ cases? and [0-9]+ shrinks?:\n(  [^\n]+\n)+Reproduce: [^\n]+\n")

# Square brackets and semicolons would break a list of blocks.
function(run_property_probe out_exit_code out_output)
  run_probe("" sueve_process_property exit_code output ${ARGN})
  string(REGEX REPLACE "[];[]" "," output "${output}")
  set(${out_exit_code} "${exit_code}" PARENT_SCOPE)
  set(${out_output} "${output}" PARENT_SCOPE)
endfunction()

function(check_flags_of_block name block)
  string(REGEX REPLACE ".*Reproduce: ([^\n]+)\n" "\\1" flags "${block}")
  separate_arguments(flags NATIVE_COMMAND "${flags}")
  run_property_probe(exit_code output ${flags})
  expect_exit_code(${name} "${exit_code}" 1 "${output}")
  expect_contains(${name} "${output}" "${block}")
  expect_contains(${name} "${output}" "\n 1 FAILED TEST\n")
  expect_contains(${name} "${output}" "Running 1 test from 1 test suite.\n")
endfunction()

# The flags of each failure must give its complete block again.
function(check_reproduce name expected_count)
  count_check()
  run_property_probe(exit_code output --filter=ProcessFails.* ${ARGN})
  expect_exit_code(${name} "${exit_code}" 1 "${output}")
  string(REGEX MATCHALL "${FALSIFIED_REGEX}" blocks "${output}")
  list(LENGTH blocks count)
  if(NOT count EQUAL expected_count)
    report_check_failure(${name} "${count} blocks, expected ${expected_count}\n${output}")
  endif()
  foreach(block IN LISTS blocks)
    check_flags_of_block(${name} "${block}")
  endforeach()
endfunction()

check_reproduce(reproduce_with_a_seed 2 --seed=1)
check_reproduce(reproduce_with_a_random_seed 2)
check_reproduce(reproduce_with_shuffle_and_repeat 6
  --shuffle --repeat=3 --seed=5 --property-cases=200)
check_reproduce(reproduce_a_sum_of_zero 4
  --repeat=2 --seed=18446744073709551615)

check_process(reproduce_a_parameter_without_a_name PROBE sueve_process_property EXIT 1
  CONTAINS "\n  argument 2 = \""
  ARGUMENTS --filter=ProcessFails.StaysSmall --seed=5)
check_process(reproduce_line_has_the_cases PROBE sueve_process_property EXIT 1
  CONTAINS "\nReproduce: --filter=ProcessFails.StaysSmall --seed=5 --property-cases=200\n"
  ARGUMENTS --filter=ProcessFails.StaysSmall --seed=5 --property-cases=200)
check_process(reproduce_line_has_no_seed_of_zero PROBE sueve_process_property EXIT 1
  CONTAINS "\nReproduce: --filter=ProcessFails.StaysSmall --seed=1\n" LACKS "--seed=0"
  ARGUMENTS --filter=ProcessFails.StaysSmall --repeat=2 --seed=18446744073709551615)
check_process(reproduce_line_of_other_characters PROBE sueve_process_property EXIT 1
  CONTAINS "\nReproduce: \"--filter=ProcessFails.Gr????e-ProcessFails.GrABCDe\" --seed=5\n"
  ARGUMENTS --filter=ProcessFails.Gr* --seed=5)
