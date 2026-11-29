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
| `--fail-fast` | Skip the remaining test cases after the first failed test case |
| `--list-tests` | Print the full names and run nothing |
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

A filter that matches nothing prints a warning. The exit code is 0:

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

## Exit codes

| Code | Meaning |
| --- | --- |
| 0 | No failure. Also for `--help`, `--list-tests` and a filter that matches nothing |
| 1 | One or more failed test cases or run-level failures, in any repeat |
| 2 | Usage error or registration error |
| 3 | The executable has no test cases |

```mermaid
flowchart TD
  start["init() and run_all()"] --> help{"--help?"}
  help -- yes --> zero_help["0"]
  help -- no --> usage{"Error in a flag<br>or a variable?"}
  usage -- yes --> two_usage["2"]
  usage -- no --> names{"Registration error?"}
  names -- yes --> two_names["2"]
  names -- no --> none{"No test cases?"}
  none -- yes --> three["3"]
  none -- no --> list{"--list-tests?"}
  list -- yes --> zero_list["0"]
  list -- no --> match{"Filter matches<br>nothing?"}
  match -- no --> run["Run the test cases"]
  match -- yes --> failure
  run --> failure{"Any failed test case<br>or run-level failure?"}
  failure -- yes --> one["1"]
  failure -- no --> zero["0"]
```

One code can have more than one cause. See [Limits](limits.md#exit-codes).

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
| `fail_fast` | `false` | `--fail-fast` |
| `list_tests` | `false` | `--list-tests` |

Here, sueve does not remove blanks from the filter. A filter with more than one `-` prints an error, and the exit code is 2.
A `repeat` below 1 runs the test cases one time.

See [Reporters and hosts](reporters_and_hosts.md) for your own reporter and host.
