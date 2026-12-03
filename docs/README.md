<p align="center">
  <img src="sueve_logo.png" alt="sueve" width="640">
</p>

# sueve user guide

sueve is a C++20 testing library for game engines and other C++ projects.
Its macros and its console output are like those of GoogleTest.

- It needs only CMake, a C++20 compiler and the C++ standard library.
- It finds each test case without a list. You write `TEST`, and the test case runs.
- It works in projects that turn off exceptions and RTTI. An `ASSERT_*` check uses `return`, not `throw`.
- On Windows, it writes coloured output in a console, and plain text to a file or a pipe.
- You can give it your own output, clock and reporters.
- It has property tests that shrink a failed case, benchmarks with a baseline, and a JSON results file.

## A first look

```cpp
#include <string>

#include "sueve/sueve_unit.hpp"

namespace {

std::string greeting(const std::string& name) { return "Hello, " + name; }

}  // namespace

TEST(Greeting, UsesTheName) { EXPECT_EQ(greeting("Ana"), "Hello, Ana"); }

TEST(Greeting, EndsWithAMark) {
  EXPECT_EQ(greeting("Ana"), "Hello, Ana!") << "the mark is missing";
}
```

The second test case fails on purpose. The run prints this text:

```text
[==========] Running 2 tests from 1 test suite.
[----------] 2 tests from Greeting
[ RUN      ] Greeting.UsesTheName
[       OK ] Greeting.UsesTheName (0 ms)
[ RUN      ] Greeting.EndsWithAMark
first_test.cpp(14): error: Expected equality of these values:
  greeting("Ana")
    Which is: "Hello, Ana"
  "Hello, Ana!"
the mark is missing
[  FAILED  ] Greeting.EndsWithAMark (0 ms)
[----------] 2 tests from Greeting (0 ms total)

[==========] 2 tests from 1 test suite ran. (0 ms total)
[  PASSED  ] 1 test.
[  FAILED  ] 1 test, listed below:
[  FAILED  ] Greeting.EndsWithAMark

 1 FAILED TEST
```

The program then returns the exit code 1.

The real output shows the file path that the compiler gives. This guide shows only the file name.

## Pages

| Page | Contents |
| --- | --- |
| [Build and use](build.md) | Add sueve to a CMake project. Static and shared builds. Exceptions off |
| [Test cases](test_cases.md) | `TEST`, `TEST_F`, fixtures, suite hooks and the lifecycle |
| [Parameterized tests](parameterized_tests.md) | `TEST_P`, `INSTANTIATE_TEST_SUITE_P` and value lists |
| [Typed tests](typed_tests.md) | `TYPED_TEST_SUITE`, `TYPED_TEST` and type lists |
| [Checks](checks.md) | Each check macro, messages, trace lines, matchers and skips |
| [Properties](properties.md) | `PROPERTY`, `ASSUME`, generators, and how sueve shrinks a failed case |
| [Benchmarks](benchmarks.md) | `BENCHMARK`, measurements and the comparison with a baseline |
| [Value printing](printing.md) | How messages show your types |
| [Run the test cases](running.md) | Command line, filter, environment variables, output and exit codes |
| [Results file](results.md) | The JSON file of `--results` |
| [Reporters and hosts](reporters_and_hosts.md) | Your own reporter, output and clock |
| [Configuration](configuration.md) | CMake options, macros and supported compilers |
| [Limits](limits.md) | All known limits. Read this page before you depend on sueve |
| [Work on sueve](development.md) | Build sueve alone and run its own tests and checks |

## Terms

| Term | Meaning |
| --- | --- |
| Test case | The code of one `TEST`, `TEST_F`, `PROPERTY` or `BENCHMARK`, one value of a `TEST_P`, or one type of a `TYPED_TEST` |
| Suite | All test cases with the same first macro argument. For a parameterized test, all test cases of one instantiation. For a typed test, all test cases of one type |
| Full name | `Suite.Name`, for example `Greeting.UsesTheName`, `Common/TextureSize.IsAPowerOfTwo/2` or `VectorMath/1.AddsTheValues` |
| Parameterized test | A `TEST_P`. It runs one body with each value of a value list |
| Instantiation | An `INSTANTIATE_TEST_SUITE_P`. It gives a value list to the parameterized tests of a fixture |
| Value list | The values of an instantiation, for example `sueve::values(1, 2)` |
| Typed test | A `TYPED_TEST`. It runs one body with each type of a type list |
| Type list | The types of a typed test, for example `sueve::Types<float, double>` |
| Fixture | A class that derives from `sueve::Test`. It gives its members to test cases |
| Check | An `EXPECT_*` or `ASSERT_*` macro |
| Message | The text that sueve prints for a failure |
| Failure | The result of a check that does not pass |
| Fatal failure | The failure of an `ASSERT_*` or of `FAIL()`. It also stops the current function |
| Run-level failure | A failure outside a test case, for example in a suite hook |
| Run | One call of `sueve::run_all()` |
| Repeat | One pass of a run through the selected test cases. `--repeat` sets their number |
| Seed | The number that sets the random order of `--shuffle` and the cases of the properties |
| Property | A test case that runs its body with many generated arguments |
| Case | One run of the body of a property, with one set of arguments |
| Generator | A function that makes the value of one parameter of a property from a `Source` |
| Shrink | A smaller case that also fails. Shrinking looks for the smallest failed case |
| Counterexample | The arguments of the smallest failed case |
| Benchmark | A test case that measures the time of a loop |
| Iteration | One pass through the loop of a benchmark |
| Sample | The time of a fixed number of iterations. A measurement has many samples |
| Results file | The JSON file that `--results` writes |
| Baseline | A results file of an earlier `--bench` run. sueve compares the benchmarks with it |
| Regression | A benchmark that is slower than in the baseline, by more than the threshold |
| Strict gate | The verdict of a run with `--strict`. In the pages for users, "gate" is this verdict. [Work on sueve](development.md) has a different gate: a script |
| Module | One executable or one shared library |
