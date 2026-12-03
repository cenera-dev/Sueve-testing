# Coming from GoogleTest

[User guide](README.md)

This page is for a person who knows GoogleTest. It shows what is the same in sueve, what is different, and what sueve leaves to CTest.

## Same macros, other spelling

The macros have the GoogleTest names. The names of functions and classes use `snake_case`:

| GoogleTest | sueve |
| --- | --- |
| `TEST`, `TEST_F` | `TEST`, `TEST_F` |
| `EXPECT_*`, `ASSERT_*` (no gMock) | The same names. See [Checks](checks.md) |
| `EXPECT_THAT(value, matcher)` | `EXPECT_THAT(value, matcher)`. You write the matcher. See [Matchers](checks.md#matchers) |
| `SUCCEED()`, `ADD_FAILURE()`, `FAIL()` | `SUCCEED()`, `ADD_FAILURE()`, `FAIL()` |
| `GTEST_SKIP() << text` | `SKIP("reason") << text`. The reason is necessary |
| `SCOPED_TRACE(message)`, `testing::ScopedTrace` | `SCOPED_TRACE(message)`, `sueve::ScopedTrace`. See [Trace lines](checks.md#trace-lines) |
| `testing::Test`, `SetUp()`, `TearDown()` | `sueve::Test`, `set_up()`, `tear_down()` |
| `SetUpTestSuite()`, `TearDownTestSuite()` | `set_up_test_suite()`, `tear_down_test_suite()` |
| `HasFatalFailure()` | `sueve::has_fatal_failure()` |
| `TEST_P`, `testing::TestWithParam<T>`, `GetParam()` | `TEST_P`, `sueve::TestWithParam<T>`, `get_param()` |
| `INSTANTIATE_TEST_SUITE_P` | `INSTANTIATE_TEST_SUITE_P` |
| `Values`, `ValuesIn`, `Range`, `Bool`, `Combine` | `sueve::values`, `values_in`, `range`, `booleans`, `combine` |
| `TYPED_TEST_SUITE`, `TYPED_TEST`, `testing::Types` | `TYPED_TEST_SUITE`, `TYPED_TEST`, `sueve::Types` |
| `PrintTo(const T&, std::ostream*)` | `print_to(const T&, std::ostream&)`. See [Value printing](printing.md) |
| `testing::TestEventListener` | `sueve::Reporter`. See [Reporters and hosts](reporters_and_hosts.md) |
| `InitGoogleTest()`, `RUN_ALL_TESTS()` | `sueve::init()`, `sueve::run_all()`. See [Your own main()](build.md#your-own-main) |
| `gtest_main` | `sueve_main` |
| `gtest_discover_tests()` | `sueve_discover_tests()`. See [One CTest test for each test case](running.md#one-ctest-test-for-each-test-case) |

The full names of parameterized and typed test cases have the GoogleTest form, for example `Common/TextureSize.IsAPowerOfTwo/2` and `VectorMath/1.AddsTheValues`.

This fixture uses the sueve names:

```cpp
#include <string>
#include <vector>

#include "sueve/sueve_unit.hpp"

namespace {

class Level : public sueve::Test {
 public:
  static void set_up_test_suite() { _name = "forest"; }

 protected:
  void set_up() override { _doors = {1, 2, 3}; }
  void tear_down() override { _doors.clear(); }

  static const std::string& name() { return _name; }
  const std::vector<int>& doors() const { return _doors; }

 private:
  static inline std::string _name;
  std::vector<int> _doors;
};

void expect_door_id(int id) { EXPECT_GT(id, 0); }

}  // namespace

TEST_F(Level, HasAName) { EXPECT_EQ(name(), "forest"); }

TEST_F(Level, HasValidDoors) {
  ASSERT_EQ(doors().size(), 3U);
  for (const int id : doors()) {
    SCOPED_TRACE("door " + std::to_string(id));
    expect_door_id(id);
  }
}
```

### Parameterized and typed tests

```cpp
#include "sueve/sueve_unit.hpp"

namespace {

class TextureSize : public sueve::TestWithParam<int> {};

TEST_P(TextureSize, IsAPowerOfTwo) {
  const int size = get_param();
  EXPECT_EQ(size & (size - 1), 0) << "size " << size;
}

INSTANTIATE_TEST_SUITE_P(Common, TextureSize, sueve::values(64, 256, 1024));

template <typename T>
class Scalar : public sueve::Test {};

TYPED_TEST_SUITE(Scalar, sueve::Types<float, double>);

TYPED_TEST(Scalar, AddsZero) {
  const TypeParam value{2};
  EXPECT_EQ(value + TypeParam{0}, value);
}

}  // namespace
```

See [Parameterized tests](parameterized_tests.md) and [Typed tests](typed_tests.md).

### Flags

Each flag of sueve has no `gtest_` prefix and uses `-` in place of `_`:

| GoogleTest | sueve |
| --- | --- |
| `--gtest_filter=POSITIVE-NEGATIVE` | `--filter=POSITIVE-NEGATIVE`, with the same patterns |
| `--gtest_list_tests` | `--list-tests`. It prints one full name on each line |
| `--gtest_repeat=N` | `--repeat=N`. `N` is 1 or more |
| `--gtest_shuffle`, `--gtest_random_seed=N` | `--shuffle`, `--seed=N` |
| `--gtest_fail_fast` | `--fail-fast` |
| `--gtest_break_on_failure` | `--break-on-failure`. See [Break on failure](running.md#break-on-failure) |
| `--gtest_color=yes`, `no`, `auto` | `--color=always`, `never`, `auto` |
| `--gtest_output=json:FILE` | `--results=FILE`, in the sueve format. See [Results file](results.md) |
| `--gtest_brief=1` | `--reporter=agent`: short text for a program, in a different layout. See [Agent reporter](running.md#agent-reporter) |
| `--gtest_fail_if_no_test_selected` | `--strict`. See [Strict mode](running.md#strict-mode) |
| `GTEST_FILTER`, `GTEST_RANDOM_SEED`, `GTEST_COLOR` | `SUEVE_FILTER`, `SUEVE_SEED`, `SUEVE_COLOR` and `NO_COLOR` |

See [Run the test cases](running.md#flags) for all flags.

## What is different

### Skips and strict mode

- `SKIP()` needs a reason. A `SKIP()` without an argument does not compile.
- `SKIP()` in a suite hook is a fatal failure. It does not skip the suite.
- With `--strict`, each skip fails the run, unless the file of `--allowed-skips` has the full name of the test case.
- `--strict` also fails a test case without a check, and a test case with only `SUCCEED()`. GoogleTest has no such mode.

See [Skips](checks.md#skips) and [Strict mode](running.md#strict-mode).

### Exit codes

GoogleTest returns 0 or 1. sueve returns more codes:

| Code | Meaning |
| --- | --- |
| 0 | No failure |
| 1 | A failed test case, a run-level failure or a failed strict gate |
| 2 | An incorrect flag, a registration error or a setup error |
| 3 | The executable has no test cases |
| `N` | With `--skip-exit-code=N`: a skip and no failure |

See [Exit codes](running.md#exit-codes).

### Results file

`--results=FILE` writes JSON in the schema `sueve-results/1`. It is not the JSON or XML of GoogleTest.
For a JUnit XML file, use `ctest --output-junit`. See [What sueve leaves to CTest](#what-sueve-leaves-to-ctest).

### Output and colours

- The console output has the GoogleTest tags, for example `[ RUN      ]` and `[  FAILED  ]`.
- With `--color=auto`, sueve uses colour only in a Windows console. On other platforms, use `--color=always`.
- On Windows, a location has the MSVC form `file(line)`, so Visual Studio can open it. `--location-style=gcc` gives `file:line`.
- A trace line has the form `file(line): trace: message`, in the location style of the run. sueve writes no `Google Test trace:` header.

### The DISABLED_ prefix

sueve gives no special meaning to the prefix `DISABLED_`. A test case with this prefix runs.
Also, sueve names must not contain `_`. See [Names](test_cases.md#names) and [Disabled test cases](#disabled-test-cases).

## What sueve leaves out

sueve leaves some GoogleTest features out on purpose. Each one has a different solution.

| Feature | In sueve |
| --- | --- |
| `DISABLED_` prefix, `--gtest_also_run_disabled_tests` | `SKIP("reason")`. The reason shows in the output and in the results file |
| Death tests: `EXPECT_DEATH`, `EXPECT_EXIT` | A CTest test with the property `WILL_FAIL` |
| Sharding: `GTEST_TOTAL_SHARDS`, `GTEST_SHARD_INDEX` | `ctest -I` or `ctest -j N` |
| Repeat until a failure: `--gtest_repeat=-1` | `ctest --repeat until-fail:N` |
| A run of only the failed test cases | `ctest --rerun-failed` |
| A run again until a pass, for a flaky test case | `ctest --repeat until-pass:N` |
| JUnit XML: `--gtest_output=xml` | `ctest --output-junit FILE` |
| A timeout for each test case | The CTest property `TIMEOUT` |

### Disabled test cases

Replace the `DISABLED_` prefix with `SKIP()` and a reason:

```cpp
#include "sueve/sueve_unit.hpp"

TEST(Audio, PlaysTheIntro) { SKIP("the intro file is not in the repository"); }
```

```text
[ RUN      ] Audio.PlaysTheIntro
audio_test.cpp(3): Skipped
the intro file is not in the repository
[  SKIPPED ] Audio.PlaysTheIntro (0 ms)
```

To turn the test case on again, remove the `SKIP()`. With `--strict`, the skip fails the run until you add the full name to the file of allowed skips.

### What sueve leaves to CTest

`sueve_discover_tests()` makes one CTest test for each test case. CTest then gives the features that GoogleTest has as flags:

```cmake
cmake_minimum_required(VERSION 3.24)
project(engine LANGUAGES CXX)

add_subdirectory(external/sueve)

enable_testing()

add_executable(engine_tests engine_tests.cpp)
target_link_libraries(engine_tests PRIVATE sueve::sueve sueve_main)

sueve_discover_tests(engine_tests PROPERTIES TIMEOUT 10)
```

```sh
ctest -C Debug -j 4
ctest -C Debug --rerun-failed --output-on-failure
ctest -C Debug --repeat until-pass:3
ctest -C Debug --output-junit results.xml
ctest -C Debug -I 1,,2
ctest -C Debug -I 2,,2
```

| Command | Effect |
| --- | --- |
| `ctest -j 4` | Runs four test cases at the same time, each in its own process |
| `ctest --rerun-failed` | Runs only the test cases that failed in the last run |
| `ctest --repeat until-pass:3` | Runs a failed test case again, at most three times in total |
| `ctest --output-junit results.xml` | Writes a JUnit XML file. It needs CMake 3.21 or later |
| `ctest -I 1,,2` and `ctest -I 2,,2` | Two shards: the first runs the odd test numbers, the second the even ones |

See [One CTest test for each test case](running.md#one-ctest-test-for-each-test-case).

### Death tests

A death test checks that code ends the process. sueve runs all test cases in one process, so it has no death tests.
Put the code in a separate test executable. Then give CTest the property `WILL_FAIL`:

```cpp
#include <cstdio>
#include <cstdlib>

#include "sueve/sueve_unit.hpp"

namespace {

void open_door(int angle) {
  if (angle < 0) {
    std::fputs("negative angle\n", stderr);
    std::exit(EXIT_FAILURE);
  }
}

}  // namespace

TEST(DoorDeath, RefusesANegativeAngle) { open_door(-1); }
```

```cmake
add_executable(door_death_tests door_death_tests.cpp)
target_link_libraries(door_death_tests PRIVATE sueve::sueve sueve_main)

add_test(NAME DoorDeath.RefusesANegativeAngle
         COMMAND door_death_tests --filter=DoorDeath.RefusesANegativeAngle)
set_tests_properties(DoorDeath.RefusesANegativeAngle PROPERTIES WILL_FAIL TRUE)
```

- `WILL_FAIL` makes the CTest test pass when the exit code is not 0.
- A failed check also gives the exit code 1. So put no checks in a death test case.
- Do not call `sueve_discover_tests()` for this executable. Its CTest tests fail when the code ends the process.
- To check the message too, use `PASS_REGULAR_EXPRESSION` in place of `WILL_FAIL`. CTest then ignores the exit code.

## Not in this version

These GoogleTest features have no sueve form in this version. Each one has a simple solution:

| GoogleTest | Solution in sueve |
| --- | --- |
| `EXPECT_THROW`, `EXPECT_NO_THROW` | A `try` block with `FAIL()` in it |
| `EXPECT_PRED1` to `EXPECT_PRED5` | `EXPECT_TRUE(pred(a)) << a` |
| `EXPECT_STRCASEEQ`, wide C strings in `EXPECT_STREQ` | `EXPECT_EQ` on converted strings, for example `std::wstring_view` |
| gMock matchers, for example `HasSubstr` | Your own matcher. See [Matchers](checks.md#matchers) |
| `testing::Environment` | Your own `main()` with code before `run_all()` |
| `RecordProperty()` | A message with `<<`. The results file keeps the message |
| `TYPED_TEST_SUITE_P` | `TYPED_TEST_SUITE`, when you know the type list where you write the test cases |
| Names for values and types | The index names. Add the value to the message with `<<` |

See [Limits](limits.md#not-in-this-version) for the complete list.
