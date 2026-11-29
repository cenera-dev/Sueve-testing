cmake_minimum_required(VERSION 3.24)

include("${CMAKE_CURRENT_LIST_DIR}/sueve_check_support.cmake")
load_test_manifest()

set(EXPECTED_FILE "${sueve_source_dir}/test/bootstrap/expected_smoke_output.txt")

function(normalize text out)
  string(REPLACE "\\" "/" text "${text}")
  string(REGEX REPLACE "\\([0-9]+ ms" "(N ms" text "${text}")
  string(REPLACE "${sueve_source_dir}/" "" text "${text}")
  set(${out} "${text}" PARENT_SCOPE)
endfunction()

function(run_smoke name expected_exit out)
  count_check()
  run_test_executable(sueve_smoke exit_code output ${ARGN})
  expect_exit_code(${name} "${exit_code}" ${expected_exit} "${output}")
  normalize("${output}" output)
  set(${out} "${output}" PARENT_SCOPE)
endfunction()

function(expect_same name actual expected)
  if(actual STREQUAL "" OR NOT actual STREQUAL expected)
    report_check_failure(${name} "actual:\n${actual}\nexpected:\n${expected}")
  endif()
endfunction()

file(READ "${EXPECTED_FILE}" expected)
string(REPLACE "\r" "" expected "${expected}")
run_smoke(output 1 output --color=never --location-style=msvc)
expect_same(output "${output}" "${expected}")

run_smoke(filter 0 output --color=never --filter=Smoke.Passes)
expect_contains(filter "${output}" "Running 1 test from 1 test suite.")
expect_contains(filter "${output}" "[       OK ] Smoke.Passes")
expect_contains(filter "${output}" "[  PASSED  ] 1 test.")

run_smoke(list 0 output --list-tests)
expect_same(list "${output}"
  "Smoke.Passes\nSmoke.ExpectContinues\nSmoke.AssertStops\nSmoke.Skips\nSmoke.FloatAndStrings\nSmoke.CustomPrint\nSmoke.HelperFatal\nSmokeFixture.SetUpAndTearDown\n")

run_smoke(shuffle 1 output --color=never --shuffle --seed=7)
run_smoke(shuffle 1 second_output --color=never --shuffle --seed=7)
expect_contains(shuffle "${output}" "Note: shuffle seed = 7\n")
expect_same(shuffle "${output}" "${second_output}")
string(REPLACE "[ RUN      ]" "run:" run_order "${output}")
string(REGEX MATCHALL "run: [^\n]+\n" run_lines "${run_order}")
list(JOIN run_lines "" run_order)
string(REPLACE "run: " "" run_order "${run_order}")
run_smoke(shuffle 0 order --list-tests)
run_smoke(shuffle 0 shuffled_order --list-tests --shuffle --seed=7)
expect_same(shuffle "${run_order}" "${shuffled_order}")
if(order STREQUAL shuffled_order)
  report_check_failure(shuffle "the order did not change:\n${order}")
endif()

run_smoke(repeat 1 output --color=never --location-style=msvc --repeat=2)
expect_same(repeat "${output}"
  "${expected}\nRepeating all tests (iteration 2) . . .\n\n${expected}")

run_smoke(usage_error 2 output --bogus)
expect_contains(usage_error "${output}" "--bogus")

run_smoke(help 0 output --help)
expect_contains(help "${output}" "--filter=")

string(ASCII 27 escape)
set(green "${escape}[32m")
set(red "${escape}[31m")
set(yellow "${escape}[33m")
set(default "${escape}[0m")
set(colored "${expected}")
foreach(tag IN ITEMS "==========" "----------" " RUN      " "       OK " "  PASSED  ")
  string(REPLACE "[${tag}]" "${green}[${tag}]${default}" colored "${colored}")
endforeach()
string(REPLACE "[  FAILED  ]" "${red}[  FAILED  ]${default}" colored "${colored}")
string(REPLACE "[  SKIPPED ]" "${yellow}[  SKIPPED ]${default}" colored "${colored}")
string(REPLACE " 5 FAILED TESTS" "${red} 5 FAILED TESTS${default}" colored "${colored}")
run_smoke(color 1 output --color=always --location-style=msvc)
expect_same(color "${output}" "${colored}")

finish_checks(sueve_check_smoke)
