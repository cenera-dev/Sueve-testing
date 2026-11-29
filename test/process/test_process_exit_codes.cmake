check_process(passes PROBE sueve_process_passing EXIT 0
  CONTAINS "[  PASSED  ] 1 test.\n")
check_process(fails PROBE sueve_process_failing EXIT 1
  CONTAINS "[  FAILED  ] ProcessTest.Fails\n\n 1 FAILED TEST\n")
check_process(fails_with_objects PROBE sueve_process_failing_objects EXIT 1
  CONTAINS "[  FAILED  ] ProcessTest.Fails\n\n 1 FAILED TEST\n")
check_process(no_tests PROBE sueve_process_no_tests EXIT 3
  CONTAINS "No tests registered.")
check_process(duplicate PROBE sueve_process_duplicate EXIT 2
  CONTAINS "'ProcessTest.Duplicate'" LACKS "[ RUN      ]")

check_process(static_failure PROBE sueve_process_static_failure EXIT 1
  CONTAINS "error: \n" LACKS "[  FAILED  ]")
check_process(static_failure_without_match PROBE sueve_process_static_failure EXIT 1
  CONTAINS "error: \n" ARGUMENTS --filter=None.*)
check_process(static_failure_with_list PROBE sueve_process_static_failure EXIT 0
  CONTAINS "ProcessTest.Passes\n" LACKS "error" ARGUMENTS --list-tests)

check_process(leftover_argument PROBE sueve_process_passing EXIT 2
  CONTAINS "leftover" LACKS "[ RUN      ]" ARGUMENTS leftover)
check_process(help PROBE sueve_process_passing EXIT 0
  CONTAINS "--filter=" LACKS "[ RUN      ]" ARGUMENTS --help --bogus)
check_process(list PROBE sueve_process_passing EXIT 0
  CONTAINS "ProcessTest.Passes\n" LACKS "[" ARGUMENTS --list-tests)

string(ASCII 27 escape)
check_process(no_color_in_a_pipe PROBE sueve_process_passing EXIT 0
  CONTAINS "[  PASSED  ]" LACKS "${escape}")
check_process(color_variable PROBE sueve_process_passing EXIT 0
  CONTAINS "${escape}[32m[  PASSED  ]" ENVIRONMENT SUEVE_COLOR=always)
check_process(filter_variable PROBE sueve_process_passing EXIT 0
  CONTAINS "No tests matched the filter 'None.*'." ENVIRONMENT SUEVE_FILTER=None.*)
check_process(seed_variable PROBE sueve_process_passing EXIT 2
  CONTAINS "SUEVE_SEED" ENVIRONMENT SUEVE_SEED=x)
