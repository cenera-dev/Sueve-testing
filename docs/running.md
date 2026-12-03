# Run the test cases

[User guide](README.md)

The examples on this page use this test executable:

```cpp
#include "sueve/sueve_unit.hpp"

TEST(Door, Opens) { EXPECT_EQ(1, 1); }

TEST(Door, Closes) { EXPECT_EQ(2, 2); }

TEST(Window, Opens) { SKIP("no window"); }

TEST(Window, Closes) { EXPECT_EQ(3, 4); }
```

## Flags

| Flag | Effect |
| --- | --- |
| `--filter=PATTERN` | Run only the test cases that match the filter |
| `--repeat=N` | Run the selected test cases `N` times. `N` is 1 or more |
| `--shuffle` | Run the suites, and the test cases in each suite, in a random order |
| `--seed=N` | Set the seed of the run. 0 selects a random seed with `--shuffle`, or when the run selects a test case of `Kind::PROPERTY` |
| `--color=MODE` | `auto`, `always` or `never` |
| `--location-style=STYLE` | `auto`, `msvc` for `file(line)`, or `gcc` for `file:line` |
| `--reporter=KIND` | `console` (the default) or `agent`. See [Agent reporter](#agent-reporter) |
| `--fail-fast` | Skip the remaining test cases after the first failed test case |
| `--break-on-failure` | Stop in the attached debugger at each failure. See [Break on failure](#break-on-failure) |
| `--list-tests` | Print the full names and run nothing |
| `--list-format=FORMAT` | `text` (the default) or `machine`. It needs `--list-tests`. See [Machine form of the list](#machine-form-of-the-list) |
| `--strict` | Fail a run that proves too little. See [Strict mode](#strict-mode) |
| `--allowed-skips=FILE` | Allow the skips of the test cases in `FILE`. It needs `--strict` |
| `--skip-exit-code=N` | Return `N` in place of 0 when a test case is skipped. `N` is 4 to 255, or 0 for off. See [Skip exit code](#skip-exit-code) |
| `--results=FILE` | Write the results to `FILE`. See [Results file](results.md) |
| `--property-cases=N` | Run `N` cases of each property. See [Properties](properties.md#cases-and-seed) |
| `--bench` | Measure the benchmarks, and run no other test cases. See [Benchmarks](benchmarks.md#measure) |
| `--bench-samples=N`, `--bench-time=MS` | Set the samples of a benchmark. They need `--bench` |
| `--baseline=FILE`, `--bench-threshold=N`, `--fail-on-regression` | Compare the benchmarks with a baseline. See [Baseline](benchmarks.md#baseline) |
| `--help` | Print the usage and run nothing |

- Write a value with `=`. The form `--filter PATTERN` is an error.
- After an error in a flag, sueve prints the error and the usage. The exit code is 2.
- `--help` has priority over all errors in flags and environment variables.
- `sueve_main` accepts no other arguments. To add arguments, write [your own main()](build.md#your-own-main).

## Filter

A filter is `POSITIVE[-NEGATIVE]`. Each part is a list of patterns, with `:` between them.
A pattern must match the complete full name. `*` matches zero or more characters. `?` matches one character.

A test case runs when it matches a positive pattern and no negative pattern.

| Filter | Test cases |
| --- | --- |
| `*` | All |
| `Door.*` | All of the suite `Door` |
| `Door.*:Window.Op*` | All of `Door`, and those of `Window` that start with `Op` |
| `-*.Closes` | All, except those with the name `Closes` |
| `Door.*-*.Closes` | All of `Door`, except those with the name `Closes` |

- An empty positive part means `*`. An empty pattern has no effect.
- A filter can have one `-`. A second `-` is an error.
- sueve removes spaces, tabs and line ends from the start and the end of the value.

```console
> engine_tests --filter=-*.Closes --list-tests
Door.Opens
Window.Opens
```

```console
> engine_tests --filter=Door.*-*.Closes
Note: filter = Door.*-*.Closes
[==========] Running 1 test from 1 test suite.
[----------] 1 test from Door
[ RUN      ] Door.Opens
[       OK ] Door.Opens (0 ms)
[----------] 1 test from Door (0 ms total)

[==========] 1 test from 1 test suite ran. (0 ms total)
[  PASSED  ] 1 test.
```

A filter that matches nothing prints a warning. Without `--strict`, the exit code is 0:

```console
> engine_tests --filter=Dor.*
No tests matched the filter 'Dor.*'.
```

## Environment variables

| Variable | Same as |
| --- | --- |
| `SUEVE_FILTER` | `--filter` |
| `SUEVE_SEED` | `--seed` |
| `SUEVE_COLOR` | `--color` |
| `NO_COLOR` | `--color=never`, for each value that is not empty |

A flag has priority over a `SUEVE_*` variable. `SUEVE_COLOR` has priority over `NO_COLOR`.

- An empty variable has no effect.
- An incorrect `SUEVE_*` value is an error, also when a flag sets the same option.
- `SUEVE_SEED` does not turn on `--shuffle`.

## Shuffle and repeat

sueve prints the seed of a shuffled run, and of a run that selects a test case of `Kind::PROPERTY`.
For a shuffled run, use `--shuffle` and the same seed to get the same order again:

```console
> engine_tests --shuffle --seed=1 --filter=Door.*
Note: filter = Door.*
Note: shuffle seed = 1
[==========] Running 2 tests from 1 test suite.
[----------] 2 tests from Door
[ RUN      ] Door.Closes
[       OK ] Door.Closes (0 ms)
[ RUN      ] Door.Opens
[       OK ] Door.Opens (0 ms)
[----------] 2 tests from Door (0 ms total)

[==========] 2 tests from 1 test suite ran. (0 ms total)
[  PASSED  ] 2 tests.
```

With `--repeat`, the first repeat uses the seed, the second uses the seed plus 1, and so on.
Each repeat prints its own header and its own results:

```console
> engine_tests --repeat=2 --filter=Door.Opens
Note: filter = Door.Opens
[==========] Running 1 test from 1 test suite.
[----------] 1 test from Door
[ RUN      ] Door.Opens
[       OK ] Door.Opens (0 ms)
[----------] 1 test from Door (0 ms total)

[==========] 1 test from 1 test suite ran. (0 ms total)
[  PASSED  ] 1 test.

Repeating all tests (iteration 2) . . .

[==========] Running 1 test from 1 test suite.
[----------] 1 test from Door
[ RUN      ] Door.Opens
[       OK ] Door.Opens (0 ms)
[----------] 1 test from Door (0 ms total)

[==========] 1 test from 1 test suite ran. (0 ms total)
[  PASSED  ] 1 test.
```

With `--fail-fast`, the skipped test cases have the reason `fail-fast`, and no new repeat starts.
A suite that starts after the failed test case runs no hooks.

## Break on failure

With `--break-on-failure`, the process breaks into the attached debugger at each failure.
Use it when you start the test executable from Visual Studio with the debugger (F5).

```mermaid
flowchart LR
  check["Failed check in a test case or a suite hook"] --> reporters["Reporters get the failure"]
  reporters --> flush["Host flushes the output"]
  flush --> attached{"Debugger attached?"}
  attached -- yes --> brk["Break into the debugger"]
  attached -- no --> next["Continue the run"]
  brk -- continue --> next
```

1. Start the test executable in the debugger with `--break-on-failure`.
2. When the debugger breaks, open the call stack.
3. Go up to the frame of your check: `EXPECT_*`, `ASSERT_*` or `ADD_FAILURE()`.
4. Continue the run. The run continues as it does without the flag. After `ASSERT_*`, the test case ends.

Without a debugger, the flag only flushes the output at each failure. The run, the output and the exit code do not change.
The flag also breaks at a failure of a suite hook and at a run-level failure. A run-level failure has no output yet at the break.
A property does not break at each failed case of the search. It breaks one time for each failure of its shrunk case, after the shrink, when it reports the failure.
There, your check is not in the call stack: the message gives the counterexample.
A failure that a reporter causes while it handles a failure does not break.
After a fatal failure of a suite set-up, the run breaks one time, not again for each test case of the suite.
A nested run with its own `RunConfig` does not use the flag of the outer run. A nested `run_all()` without a config uses the flags of the command line.
A failure that a nested run gives to the outer test case breaks in the outer run only when the nested run does not use the flag.
With `--reporter=agent`, the failure text comes at the end of the test case, after the break.
For more cases, see [Limits](limits.md#break-on-failure).

In code, set `break_on_failure` in the `RunConfig`:

```cpp
#include "sueve/sueve.hpp"

TEST(Door, Opens) { EXPECT_EQ(1, 2); }

int main() {
  const sueve::RunConfig config{.break_on_failure = true};
  return sueve::run_all(config, sueve::default_host());
}
```

The host makes the break. See [Your own host](reporters_and_hosts.md#your-own-host).
Of the hosts of sueve, only `WindowsHost` breaks. `StdHost` does nothing. See [Limits](limits.md#break-on-failure).

## Output

```console
> engine_tests --filter=Window.*
Note: filter = Window.*
[==========] Running 2 tests from 1 test suite.
[----------] 2 tests from Window
[ RUN      ] Window.Opens
engine_tests.cpp(7): Skipped
no window
[  SKIPPED ] Window.Opens (0 ms)
[ RUN      ] Window.Closes
engine_tests.cpp(9): error: Expected equality of these values:
  3
  4
[  FAILED  ] Window.Closes (0 ms)
[----------] 2 tests from Window (0 ms total)

[==========] 2 tests from 1 test suite ran. (0 ms total)
[  PASSED  ] 0 tests.
[  SKIPPED ] 1 test, listed below:
[  SKIPPED ] Window.Opens
[  FAILED  ] 1 test, listed below:
[  FAILED  ] Window.Closes

 1 FAILED TEST
```

- `unknown file` replaces a location that sueve does not know, for example for an exception.
- The tags have colours. Red tags show failed test cases, yellow tags show skips, and the other tags are green.
- On Windows, `auto` turns colour on when the output goes to a console.
- On other platforms, `auto` turns colour off. Use `--color=always` there.
- The `msvc` style is the default on Windows. Visual Studio can open such a location from its Output window.
- The text is UTF-8. On Windows, output to a file or a pipe has CRLF line ends.

`--location-style=gcc` gives the other form of location. It is the default on other platforms:

```console
> engine_tests --filter=Window.Closes --location-style=gcc
Note: filter = Window.Closes
[==========] Running 1 test from 1 test suite.
[----------] 1 test from Window
[ RUN      ] Window.Closes
engine_tests.cpp:9: error: Expected equality of these values:
  3
  4
[  FAILED  ] Window.Closes (0 ms)
[----------] 1 test from Window (0 ms total)

[==========] 1 test from 1 test suite ran. (0 ms total)
[  PASSED  ] 0 tests.
[  FAILED  ] 1 test, listed below:
[  FAILED  ] Window.Closes

 1 FAILED TEST
```

## Agent reporter

`--reporter=agent` replaces the console output with short text for a program, for example an AI agent or a script:

```console
> engine_tests --reporter=agent
FAIL Window.Closes
engine_tests.cpp:9: error: Expected equality of these values:
  3
  4
repro: --filter=Window.Closes
sueve: 2 passed, 1 failed, 1 skipped, exit 1
```

- A test case that passed or is skipped prints nothing. The summary counts it.
- Each failed test case prints one block: `FAIL`, its failures, and a `repro:` line with the flags that run it again.
- The `repro:` line has `--seed` only when the run has a seed. A property has no `repro:` line: its failure has its own `Reproduce:` line.
- A run-level failure prints a block `FAIL (run level)`.
- A warning starts with `warning: `, and an error starts with `error: `.
- The last line is always the summary, also after an early stop and with `--list-tests`. It has the exit code.
  A crash is the exception: see [Crashes](limits.md#crashes). Output without a summary is a failure.
- There is no colour. The location style is `gcc`, also on Windows. `--location-style` changes it.

The output has limits. The [results file](#gate-in-the-results-file) has all failures:

| Limit | Value | When it is reached |
| --- | --- | --- |
| Blocks | 10 | Then `... and M more. See the results file.`, or `... and M more.` when sueve did not write a results file |
| Failures in a block | 5 | The last line of the fifth failure ends with ` [cut]` |
| Lines in a block | 20 | The last kept line ends with ` [cut]`. The `repro:` line stays |
| Bytes in a line | 300 | The line ends with ` [cut]`. The 300 bytes include the mark. A UTF-8 character stays whole |

With `--strict`, the summary also has the gate. A failed gate first prints its reasons, as the console does.
This example uses the test cases of [Strict mode](#strict-mode):

```console
> engine_tests --reporter=agent --strict --filter=Strict.*
gate: no_checks: Strict.HasNoCheck
gate: only_succeed: Strict.HasOnlySucceed
sueve: 3 passed, 0 failed, 0 skipped, exit 1, gate FAILED (no_checks 1, only_succeed 1)
```

The summary of a gate that passed ends with `, gate PASSED`. A gate that failed without a reason gives `, gate FAILED`.

## Strict mode

A run without a failure can still prove nothing. With `--strict`, the run has a strict gate.
The gate fails for each of these reasons, and a failed gate changes the exit code 0, or the skip exit code, to 1:

| Reason | When |
| --- | --- |
| `no_match` | The filter matches nothing |
| `no_tests_ran` | In a repeat, all selected test cases are skipped |
| `no_checks` | A test case passed without a check |
| `only_succeed` | A test case passed, and all its checks are `SUCCEED()` |
| `skip_not_allowed` | A test case is skipped, and the file of allowed skips does not have its full name |
| `bench_without_ndebug` | A selected benchmark is built without `NDEBUG`, with `--bench` |

These test cases show the reasons:

```cpp
#include "sueve/sueve_unit.hpp"

TEST(Strict, HasACheck) { EXPECT_EQ(1, 1); }

TEST(Strict, HasNoCheck) {}

TEST(Strict, HasOnlySucceed) { SUCCEED(); }
```

The reasons come after the summary:

```text
[==========] 3 tests from 1 test suite ran. (0 ms total)
[  PASSED  ] 3 tests.

gate: no_checks: Strict.HasNoCheck
gate: only_succeed: Strict.HasOnlySucceed
 GATE FAILED
```

- The console prints ten reasons at most. Then it prints the number of the other reasons.
- `--strict` has no effect on `--list-tests`.
- A failed test case is not a reason. It already fails the run.
- The skips after a failure with `--fail-fast` are not a reason.
- A benchmark needs no check.
- With `--repeat`, each repeat can add reasons. One reason of a test case comes one time.
- A run that stops early with the exit code 2 or 3 keeps that code. Its gate fails without a reason.
- A run that `--fail-fast` stopped has a gate that failed, also without a reason.
- With `--skip-exit-code=N`, a gate that passed with an allowed skip gives the exit code `N`.

### Number of checks

sueve counts each check that a test case runs: in its constructor, `set_up()`, its body, `tear_down()` and its destructor.
Each `EXPECT_*`, `ASSERT_*`, `ADD_FAILURE()`, `FAIL()` and `SUCCEED()` counts as one.
`NO_FATAL_FAILURE` counts as one, and each check in its statement also counts.

In a property, each case that ran counts as one check. A discarded case, a case of shrinking and the checks in a case do not count.

The checks in suite hooks, in a nested run and in the failure events of a reporter do not count.
The checks in a thread that does not run the test cases also do not count.

### Allowed skips

`--allowed-skips=FILE` names a text file with the full names of test cases. These test cases can be skipped:

```text
# Needs a window.
Window.Opens
Window.Resizes  # only on Windows
```

- Each line has one full name. A `#` starts a comment. sueve ignores empty lines and the blanks around a name.
- `*` and `?` have no special meaning.
- A name in the file that is not skipped, or that does not exist, is not a failure.
- sueve reads the file before the run. When it cannot read the file, the exit code is 2.
- The results file must be a different file.

### Gate in the results file

With `--results=FILE`, each result in the file has its number of checks. The file also has the gate:

```json
"gate": {
  "strict": true,
  "passed": false,
  "reasons": [
    { "reason": "no_checks", "suite": "Strict", "name": "HasNoCheck" }
  ]
}
```

A run without `--strict` has `"gate": null`. `suite` and `name` are empty for `no_match` and `no_tests_ran`.
Each result has `"checks"` and `"succeeds"`. `succeeds` is the part of `checks` that `SUCCEED()` gave.

## Exit codes

| Code | Meaning |
| --- | --- |
| 0 | No failure. Also for `--help`, `--list-tests` and, without `--strict`, a filter that matches nothing |
| 1 | One or more failed test cases or run-level failures, in any repeat. Also a failed gate with `--strict`, a regression with `--fail-on-regression`, and a results file that sueve cannot write after the run |
| 2 | Usage error, registration error or setup error |
| 3 | The executable has no test cases, or `--bench` finds no benchmarks |
| `N` | With `--skip-exit-code=N`: one or more skipped test cases, and the run has no other cause for a code above |

A setup error is an error in the `RunConfig`, or a file that sueve needs before the run and cannot use.
These files are the baseline, the file of allowed skips and the results file.
sueve writes the first, `incomplete` results file before the run. See [Results file](results.md#when-sueve-writes-the-file).

```mermaid
flowchart TD
  start["init() and run_all()"] --> help{"--help?"}
  help -- yes --> zero_help["0"]
  help -- no --> usage{"Error in a flag<br>or a variable?"}
  usage -- yes --> two_usage["2"]
  usage -- no --> setup{"Setup error?<br>Also: cannot write the<br>incomplete results file"}
  setup -- yes --> two_setup["2"]
  setup -- no --> names{"Registration error?"}
  names -- yes --> two_names["2"]
  names -- no --> none{"No test cases?"}
  none -- yes --> three["3"]
  none -- no --> list{"--list-tests?"}
  list -- yes --> zero_list["0"]
  list -- no --> benches{"--bench and<br>no benchmarks?"}
  benches -- yes --> three_bench["3"]
  benches -- no --> match{"Filter matches<br>nothing?"}
  match -- no --> run["Run the test cases"]
  match -- yes --> failure
  run --> failure{"Any failed test case<br>or run-level failure?"}
  failure -- yes --> one["1"]
  failure -- no --> gate{"--strict and<br>a failed gate?"}
  gate -- yes --> one
  gate -- no --> regression{"--fail-on-regression<br>and a regression?"}
  regression -- yes --> one
  regression -- no --> written{"--results and the file<br>cannot be written?"}
  written -- yes --> one
  written -- no --> skipped{"--skip-exit-code=N and<br>a skipped test case?"}
  skipped -- yes --> skip_code["N"]
  skipped -- no --> zero["0"]
```

An early stop with the code 2 or 3 also writes a complete results file when it can. That write does not change the code.

One code can have more than one cause. See [Limits](limits.md#exit-codes).

### Skip exit code

`--skip-exit-code=N` makes a skip visible to a test driver, for example CTest.
A run that passed returns `N` in place of 0 when it skipped one or more test cases.
The test executable:

```cpp
#include "sueve/sueve_unit.hpp"

namespace {

bool has_gpu() { return false; }

}  // namespace

TEST(Render, Clear) {
  if (!has_gpu()) {
    SKIP("no GPU");
  }
  EXPECT_TRUE(has_gpu());
}

TEST(Render, Size) { EXPECT_EQ(2 * 8, 16); }
```

Give the same code to CTest with `SKIP_RETURN_CODE`:

```cmake
enable_testing()

add_executable(render_tests render_test.cpp)
target_link_libraries(render_tests PRIVATE sueve::sueve sueve_main)

add_test(NAME render_tests COMMAND render_tests --skip-exit-code=77)
set_tests_properties(render_tests PROPERTIES SKIP_RETURN_CODE 77)
```

```console
> ctest -C Debug
Test project C:/engine/build
    Start 1: render_tests
1/1 Test #1: render_tests .....................***Skipped   0.03 sec

100% tests passed, 0 tests failed out of 1

Total Test time (real) =   0.06 sec

The following tests did not run:
	  1 - render_tests (Skipped)
```

- `N` is 4 to 255. 0 turns the skip exit code off, and is the default. Other values are an error, with the exit code 2.
- A failed test case, a failed gate and the other causes of the exit code 1 give 1, also with a skip.
- With `--strict`, a skip that is not in the file of allowed skips fails the gate. The exit code is 1.
- A skip in any repeat gives `N`.
- `--list-tests` returns 0. A list skips no test case.
- The [results file](results.md) has the exit code `N`.
- A nested run uses the skip exit code of its own `RunConfig`. Its skips do not change the exit code of the outer run.
- CTest shows the complete executable as skipped, also when other test cases passed.
  To get one CTest test for each test case, use [`sueve_discover_tests()`](#one-ctest-test-for-each-test-case).

## One CTest test for each test case

`sueve_discover_tests()` makes one CTest test for each test case of a test executable.
CTest then runs each test case in its own process. This gives you:

- A timeout for each test case, with the CTest property `TIMEOUT`.
- A crash that stops only one test case.
- Parallel runs with `ctest -j N`, and a list of test cases in the IDE.
- `ctest --rerun-failed`, `ctest --repeat` and `ctest --output-junit` for each test case.

```mermaid
flowchart LR
  build["Build of engine_tests"] --> list["engine_tests --list-tests<br>--list-format=machine"]
  list --> file["CTest file:<br>one test for each test case"]
  file --> ctest["ctest"]
  ctest --> run["engine_tests --skip-exit-code=77<br>--filter=Door.Opens"]
```

Add sueve with `add_subdirectory()` or `FetchContent` (see [Build and use](build.md)). Then call the function after `enable_testing()`:

```cmake
cmake_minimum_required(VERSION 3.24)
project(engine LANGUAGES CXX)

add_subdirectory(external/sueve)

enable_testing()

add_executable(engine_tests engine_tests.cpp)
target_link_libraries(engine_tests PRIVATE sueve::sueve sueve_main)

sueve_discover_tests(engine_tests PROPERTIES TIMEOUT 10)
```

After each build of `engine_tests`, the function lists its test cases. `ctest` then shows one line for each test case:

```console
> ctest -C Debug
Test project C:/engine/build
    Start 1: Door.Opens
1/4 Test #1: Door.Opens .......................   Passed    0.01 sec
    Start 2: Door.Closes
2/4 Test #2: Door.Closes ......................   Passed    0.01 sec
    Start 3: Window.Opens
3/4 Test #3: Window.Opens .....................***Skipped   0.01 sec
    Start 4: Window.Closes
4/4 Test #4: Window.Closes ....................***Failed    0.01 sec

75% tests passed, 1 tests failed out of 4

Total Test time (real) =   0.05 sec

The following tests did not run:
	  3 - Window.Opens (Skipped)

The following tests FAILED:
	  4 - Window.Closes (Failed)
Errors while running CTest
```

`ctest -C Debug -j 2` runs two test cases at the same time.

`--rerun-failed` runs only the test cases that failed in the last run:

```console
> ctest -C Debug --rerun-failed --output-on-failure
Test project C:/engine/build
    Start 4: Window.Closes
1/1 Test #4: Window.Closes ....................***Failed    0.01 sec
Note: filter = Window.Closes
[==========] Running 1 test from 1 test suite.
[----------] 1 test from Window
[ RUN      ] Window.Closes
engine_tests.cpp(9): error: Expected equality of these values:
  3
  4
[  FAILED  ] Window.Closes (0 ms)
[----------] 1 test from Window (0 ms total)

[==========] 1 test from 1 test suite ran. (0 ms total)
[  PASSED  ] 0 tests.
[  FAILED  ] 1 test, listed below:
[  FAILED  ] Window.Closes

 1 FAILED TEST


0% tests passed, 1 tests failed out of 1
```

`--repeat until-pass:3` runs a failed test case again, at most three times in total.
This test case always fails:

```console
> ctest -C Debug -R Window.Closes --repeat until-pass:3
Test project C:/engine/build
    Start 4: Window.Closes
1/1 Test #4: Window.Closes ....................***Failed    0.01 sec
    Start 4: Window.Closes
    Test #4: Window.Closes ....................***Failed    0.01 sec
    Start 4: Window.Closes
    Test #4: Window.Closes ....................***Failed    0.01 sec

0% tests passed, 1 tests failed out of 1
```

`--output-junit FILE` writes a JUnit XML file. A skipped test case has a `skipped` element:

```xml
<testcase name="Window.Opens" classname="Window.Opens" time="0.0089182" status="notrun">
    <skipped message="SKIP_RETURN_CODE=77"/>
```

### Options

```cmake
sueve_discover_tests(<target>
    [TEST_PREFIX <text>] [TEST_SUFFIX <text>]
    [EXTRA_ARGS <argument>...] [DISCOVERY_EXTRA_ARGS <argument>...]
    [WORKING_DIRECTORY <folder>] [PROPERTIES <name> <value>...]
    [DISCOVERY_TIMEOUT <seconds>] [DISCOVERY_MODE POST_BUILD|PRE_TEST]
    [TEST_LIST <variable>] [SKIP_EXIT_CODE <code>])
```

| Option | Default | Effect |
| --- | --- | --- |
| `TEST_PREFIX`, `TEST_SUFFIX` | Empty | Text before and after the full name in the name of the CTest test. Use them when two executables have equal full names |
| `EXTRA_ARGS` | None | Arguments for each test case, for example `--strict` or `--seed=7` |
| `DISCOVERY_EXTRA_ARGS` | None | Arguments for the list, for example `--filter=Door.*` |
| `WORKING_DIRECTORY` | The current binary folder | The folder of the list and of each test case |
| `PROPERTIES` | None | CTest properties for each test case, for example `TIMEOUT 10` or `LABELS fast` |
| `DISCOVERY_TIMEOUT` | `5` | The time in seconds that the list can take |
| `DISCOVERY_MODE` | `POST_BUILD` | `POST_BUILD` lists the test cases after each build of the executable, so a failed list stops the build. `PRE_TEST` lists them only when CTest starts. In both modes, CTest lists them again when the list is older than the executable or than the options of the function |
| `TEST_LIST` | `<target>_TESTS` | The name of a CTest variable that gets the names of the CTest tests |
| `SKIP_EXIT_CODE` | `77` | Each test case gets `--skip-exit-code=N` and the property `SKIP_RETURN_CODE N`. `0` turns it off. Other values are 4 to 255 |

Each CTest test runs this command:

```text
<executable> --skip-exit-code=<SKIP_EXIT_CODE> <EXTRA_ARGS> --filter=<filter of the test case>
```

- The filter selects only its test case. A byte of a name other than A to Z, a to z, 0 to 9 or `_` becomes `?`.
  A negative part then removes the other test cases that the `?` selects. See [Limits](limits.md#ctest-discovery).
- Each CTest test also gets `WORKING_DIRECTORY` and `DEF_SOURCE_LINE`, the file and the line of the test case.
- When the executable was not built, CTest shows one test `<TEST_PREFIX><target>_NOT_BUILT<TEST_SUFFIX>`, and it fails.
- With a multi-configuration generator, for example Visual Studio, each configuration has its own list.
  Give the configuration to `ctest` with `-C`. Without `-C`, CTest also shows the `_NOT_BUILT` test.
- Call the function more than one time for one target to get more sets of CTest tests, for example with other `EXTRA_ARGS` and another `TEST_PREFIX`.

### Discovery errors

The build fails when the executable cannot list its test cases, for example after a crash, a timeout or an exit code that is not 0.
This error comes from an unknown argument in `DISCOVERY_EXTRA_ARGS`:

```text
CMake Error at external/sueve/cmake/sueve_discover_tests.cmake:229 (message):
  sueve_discover_tests: the executable cannot list its test cases.

    Target: engine_tests
    Executable: C:/engine/build/Debug/engine_tests.exe
    Result: 2
    Output:
sueve: error: unexpected argument '--bad-flag'
```

- `Result` is the exit code, or the text of CMake, for example `Process terminated due to timeout`.
- With `PRE_TEST`, `ctest` shows the same error and runs no test.
- A list without the line `sueve-list 1`, or with a line in an unknown form, is also an error.

### Machine form of the list

`--list-tests --list-format=machine` prints the list for a program:

```console
> engine_tests --list-tests --list-format=machine
sueve-list 1
Door Opens Door.Opens C:%5Cengine%5Cengine_tests.cpp 3
Door Closes Door.Closes C:%5Cengine%5Cengine_tests.cpp 5
Window Opens Window.Opens C:%5Cengine%5Cengine_tests.cpp 7
Window Closes Window.Closes C:%5Cengine%5Cengine_tests.cpp 9
```

- The first line is `sueve-list 1`. The number changes when the form changes.
- Each other line is one test case. It has five fields with one blank between them.
- The fields are the suite, the name, the filter that selects only this test case, the file and the line.
- The fields keep letters, digits and `_ . - / : ? *`. Each other byte becomes `%` and two upper-case hexadecimal digits. A blank becomes `%20`, and `é` becomes `%C3%A9`.
- The line is a decimal number. It is `0` for a test case without a location.
- The list has the test cases that `--filter` and `--shuffle` select, in the order of the run.
- On Windows, output to a file or a pipe has CRLF line ends.

## Run from code

`run_all(config, host)` takes all options as values. It reads no flags and no environment variables:

```cpp
#include "sueve/sueve.hpp"

TEST(Door, Opens) { EXPECT_EQ(1, 1); }

TEST(Window, Opens) { EXPECT_EQ(1, 2); }

int main() {
  const sueve::RunConfig config{.filter = "Door.*", .repeat = 2};
  return sueve::run_all(config, sueve::default_host());
}
```

| Member of `RunConfig` | Default | Flag |
| --- | --- | --- |
| `filter` | `"*"` | `--filter` |
| `repeat` | `1` | `--repeat` |
| `shuffle` | `false` | `--shuffle` |
| `seed` | `0` | `--seed` |
| `color` | `ColorMode::AUTO` | `--color` |
| `location_style` | `LocationStyle::AUTO` | `--location-style` |
| `reporter` | `ReporterKind::CONSOLE` | `--reporter` |
| `fail_fast` | `false` | `--fail-fast` |
| `list_tests` | `false` | `--list-tests` |
| `strict` | `false` | `--strict` |
| `allowed_skips_path` | `std::nullopt` | `--allowed-skips` |
| `results_path` | `std::nullopt` | `--results` |
| `property_cases` | `100` | `--property-cases` |
| `bench` | `false` | `--bench` |
| `bench_samples` | `30` | `--bench-samples` |
| `bench_time_ms` | `10` | `--bench-time` |
| `baseline_path` | `std::nullopt` | `--baseline` |
| `bench_threshold` | `10.0` | `--bench-threshold` |
| `fail_on_regression` | `false` | `--fail-on-regression` |
| `skip_exit_code` | `0` | `--skip-exit-code` |
| `list_format` | `ListFormat::TEXT` | `--list-format` |
| `break_on_failure` | `false` | `--break-on-failure` |

Here, sueve does not remove blanks from the filter. A filter with more than one `-` prints an error, and the exit code is 2.
A `repeat` below 1 runs the test cases one time. A `property_cases`, `bench_samples` or `bench_time_ms` below its minimum also gets the minimum.
A negative `bench_threshold` becomes 0.

These values are errors. The run prints the error, and the exit code is 2:

- An empty text in `results_path`, `baseline_path` or `allowed_skips_path`.
- `baseline_path` or `fail_on_regression` without `bench`, and `fail_on_regression` without `baseline_path`.
- `allowed_skips_path` without `strict`.
- A `bench_threshold` that is NaN or positive infinity.
- A `skip_exit_code` that is not 0 and not 4 to 255.

`bench_samples`, `bench_time_ms` and `bench_threshold` without `bench` are not errors here. Only the flags are errors.

See [Reporters and hosts](reporters_and_hosts.md) for your own reporter and host.
