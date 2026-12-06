# Limits

[User guide](README.md)

This page lists all known limits of this version. Most limits have a simple solution.

## Not in this version

- Death tests.
- Names from the values of a parameterized test. See [Parameterized tests](#parameterized-tests).
- Names from the types of a typed test, and type-parameterized tests (`TYPED_TEST_SUITE_P`). See [Typed tests](#typed-tests).
- Built-in matchers.
- Chaos tests, fuzz tests and image tests.
- Parameterized benchmarks and benchmarks with a fixture.
- Files attached to results.
- HTML reports. They are not planned. Other tools can read the [results file](results.md).
- Parallel runs. All test cases run on one thread. Do not use checks in other threads.
- Install rules. See [Build and use](build.md).
- Sharding, a JUnit XML file, timeouts and a run of only the failed test cases. CTest gives them. See [Coming from GoogleTest](coming_from_gtest.md#what-sueve-leaves-to-ctest).

## Executables and libraries

### Test cases in a static library

The linker takes an object from a static library only when something uses it.
An object that contains only test cases is not used, so its test cases do not run. There is no error.
Compile test sources directly into the test executable.

### One test executable

Put all test cases of a program in the executable. sueve does not support test cases in more than one module of a program.

- On GCC, equal class names in two modules can remove a test case without an error.
- On MSVC, with a static sueve in each module, each module has its own list of test cases.
- A suite with test cases in two modules can be a registration error: each module can have its own fixture identity.

You can have many test executables. Each one is a separate program.

### Equal names

Equal full names in one namespace of one module do not compile or do not link.
When a test and a benchmark in two sources have them, the run usually stops with a registration error.
With link-time optimization, the linker can report them first.
When two modules of a program have them, the program can lose a test case without an error.

### Shared library

- The DLL and the executable must use the same compiler version and the same runtime library.
- A build with `SUEVE_EXCEPTIONS` off needs exceptions and RTTI off in your targets too.

### Link without CMake

`sueve_main.lib` contains `main()`. With the MSVC linker, set `/SUBSYSTEM:CONSOLE`. CMake sets it for you.

## Test cases and fixtures

### Names with an underscore

The class name of a test case joins the two names with `_`. `TEST(A_B, C)` and `TEST(A, B_C)` make the same class.
The same is true for `BENCHMARK` and `PROPERTY`, also between the macros: `TEST(A_B, C)` and `BENCHMARK(A, B_C)` make the same class.
Do not use `_` in the names.

### Benchmarks and NDEBUG

sueve cannot see a macro `NDEBUG` whose text is `NDEBUG`, or that has parameters.
With `--bench`, it then prints an incorrect warning: `A benchmark is built without NDEBUG`.
Define the macro without parameters, and without a value or with a different value.
Change it only when it is defined, so that a debug build stays a debug build:

```cpp
#ifdef NDEBUG
#undef NDEBUG
#define NDEBUG 1
#endif
#include "sueve/sueve_bench.hpp"

BENCHMARK(Door, Opens) {
  while (bench.keep_running()) {
  }
}
```

### TEST_F and BENCHMARK in one suite

A suite with `TEST_F` cannot have a `BENCHMARK`: it is a registration error. Use a different suite name for the benchmark:

```cpp
#include "sueve/sueve.hpp"

class Door : public sueve::Test {};

TEST_F(Door, Opens) { SUCCEED(); }

BENCHMARK(DoorBench, Opens) {
  while (bench.keep_running()) {
  }
}
```

### TEST_F with an alias

The argument of `TEST_F` can be an alias. Its class can have a member type with the same name as the alias.
When that member type is another fixture, sueve uses the suite hooks and the identity of that other fixture. There is no error.
The identity decides if all test cases of a suite have the same fixture.
Give the alias a different name.

### TEST_F with a namespace

`TEST_F(engine::Door, Opens)` does not compile. Use an alias or a `using` declaration:

```cpp
#include "sueve/sueve_unit.hpp"

namespace engine {

class Door : public sueve::Test {};

}  // namespace engine

using engine::Door;

TEST_F(Door, Opens) { EXPECT_EQ(1, 1); }
```

### Reserved names

Do not use names that start with `SueveDetail`, `sueve_detail_` or `_sueve_detail_` in a fixture or test body.

### Fixture macros

- A fixture name that is a macro with a comma in its expansion can fail to compile. Use an alias.
- A name that another macro makes is not expanded, for example `TEST(Suite, __LINE__)`.
- To expand such a name, put one more macro around `TEST`.
- A macro with `...` around `TEST` does not compile with the traditional MSVC preprocessor. Use named parameters.

```cpp
#include "sueve/sueve_unit.hpp"

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define ENGINE_TEST(suite, name) TEST(suite, name)

ENGINE_TEST(Wrapped, Passes) { EXPECT_EQ(1, 1); }
```

### Hidden names

A test body is a member function. The members of its class and of its base classes hide equal outer names.
Examples are `Test`, `set_up` and `tear_down`. Qualify a call of an outer function:

```cpp
#include "sueve/sueve_unit.hpp"

namespace {

int set_up_count = 0;

}  // namespace

void set_up() { ++set_up_count; }

TEST(HiddenNames, Qualify) {
  set_up();    // calls the function of sueve::Test
  ::set_up();  // calls the function above
  EXPECT_EQ(set_up_count, 1);
}
```

Without the qualifier, the call can run the member, and there is no error.
The class of a test case has a name such as `Door_Opens_SueveTest`. It hides an equal name in the fixture.

### Suite hooks

A private hook does not compile, also when it is in a base class of the fixture.
An overloaded hook does not compile. Other members with the name of a hook do not compile.

### Destructors that throw

A fixture destructor that throws an exception calls `std::terminate()`. The process ends.

## Parameterized tests

### Names and output

- A name has only the index of the value, for example `IsAPowerOfTwo/2`. You cannot give a name to a value.
- The output does not show the value. Add it to the message with `<<`.
- The prefix must not be empty.

### A suite without an instantiation

A `TEST_P` without `INSTANTIATE_TEST_SUITE_P` is a registration error. So a library cannot have parameterized tests that only other projects instantiate.
Put the `TEST_P` macros and the instantiation in the same test executable.

### The fixture name

`TEST_P` and `INSTANTIATE_TEST_SUITE_P` must use the same fixture name. An alias of the fixture has a different name.
It gives two registration errors: a suite without an instantiation, and an instantiation without `TEST_P`.

### Values before main()

- sueve makes all values and test cases before `main()` starts. A large range uses much memory, for example `sueve::range(0, 1'000'000)` makes one million test cases.
- The value list can use the variables above it in the same source file. It cannot safely use a variable of another source file, because C++ does not set the order between source files.
- An exception in the value list ends the process.
- sueve keeps the values until the process ends. A leak report at the exit lists them.

### Range

`sueve::range()` adds the step to the last value until the value is not less than the end.
For an integer type, sueve stops before a value that does not fit in the type. For example, `sueve::range<std::uint8_t>(250, 255, 10)` gives only 250.
For a class type, the result of the addition must fit in the type.
A floating-point step adds rounding errors, for example `sueve::range(0.0, 1.0, 0.1)` can give 11 values.

### get_param()

`get_param()` works only in a fixture that `TEST_P` makes. A fixture object that you make yourself has no value.
Its `get_param()` writes an error to the standard error stream and ends the process with the exit code 3. No summary follows.
A test case that a program runs without its instantiation, for example a copy of the `TestCase` without its `instance`, fails.
A copy of the `TestCase` with the `fixture_id` of another fixture also fails.
A copy with the `run` function of another `TEST_P` of the same fixture does not fail.
It runs the body of that `TEST_P` with the `instance` of the copy.

## Typed tests

### Names and output

- A suite name has only the index of the type, for example `VectorMath/1`. You cannot give a name to a type.
- The output does not show the type. Add a text to the message with `<<`.

### The type list

- Write `TYPED_TEST_SUITE` before the `TYPED_TEST` macros of its fixture, in the same namespace.
- One fixture has one type list. To use the same tests with two lists, write two fixture templates.
- A type list that you write in the macro can contain commas, for example `TYPED_TEST_SUITE(VectorMath, sueve::Types<float, double>)`.
- `TYPED_TEST_SUITE` has no third argument for names.
- Each type makes a class for each `TYPED_TEST`. A long type list makes the compilation slower.

### The fixture template

- The fixture template has one type parameter. More parameters must have default arguments.
- Use `this->` or `TestFixture::` for the members of the fixture in the body.
- Two fixture templates with the same name in two namespaces give equal suite names. That is a registration error.

## Checks

### Functions that return void

`ASSERT_*`, `FAIL()` and `SKIP()` contain a `return`, so they compile only in a function that returns `void`.
They leave only that function or that lambda.
A constructor or destructor cannot contain them directly. Call a `void` function from there, or use `set_up()`.
Use them in a helper function, and call it with `ASSERT_NO_FATAL_FAILURE`.

A `return`, a `SKIP()` or an `ASSERT_*` in the argument of `NO_FATAL_FAILURE` leaves only that statement.

### Braces

A check without braces in an `if` works correctly, but GCC and Clang can give a dangling-else warning. Use braces:

```cpp
#include "sueve/sueve_unit.hpp"

TEST(Braces, AreBetter) {
  const bool online = false;
  if (online) {
    EXPECT_TRUE(online);
  }
}
```

### Commas

The preprocessor reads a comma outside parentheses as the end of an argument.
Put parentheses around such an argument:

```cpp
#include <utility>

#include "sueve/sueve_unit.hpp"

TEST(Commas, NeedParentheses) {
  const std::pair<int, int> origin;
  EXPECT_EQ(origin, (std::pair<int, int>(0, 0)));
}
```

The argument of `NO_FATAL_FAILURE` is a statement, so call a function or a lambda there.

### Many checks in one test case

The clang-tidy check `readability-function-cognitive-complexity` adds 2 for each check of sueve.
With its default threshold of 25, a test body without other control flow can have 12 checks.
With 13 checks, clang-tidy gives a warning. Loops and conditions decrease the limit.
Move some checks to a function.

### A check in a check

A check in an operand, in a streamed text or in `NO_FATAL_FAILURE` can give a shadow warning.
The warning is `-Wshadow` with GCC and `-Wshadow-uncaptured-local` with Clang.
An example is `EXPECT_NO_FATAL_FAILURE(EXPECT_EQ(1, 1))`. Put the inner check in a function:

```cpp
#include "sueve/sueve_unit.hpp"

namespace {

void check_sum() { EXPECT_EQ(1 + 1, 2); }

}  // namespace

TEST(Nested, NoShadow) { EXPECT_NO_FATAL_FAILURE(check_sum()); }
```

### Short names

- The preprocessor replaces a short `EXPECT_*` or `ASSERT_*` name also when no `(` follows it.
- Some headers define `FAIL` or `SUCCEED`, for example `odbcss.h`. With such a header after sueve, `FAIL()` can do nothing.
- Other libraries define `BENCHMARK` too, for example Google Benchmark. One source cannot use both short names.

Define `SUEVE_NO_SHORT_MACROS` in these cases. See [Configuration](configuration.md#macros-that-you-can-define).

### Pointers and NULL

A comparison of a pointer with `NULL` does not compile. Use `nullptr`.

### C strings and arrays

- `EQ` and the other comparisons compare two C strings or two `char` arrays as pointers. Use `STREQ`.
- A comparison of two arrays that are not `char` arrays does not compile. Use `std::array` or pointers.
- An operand that is an array of unknown bound prints as an address.

### Enumerations

A comparison of an unscoped enumeration with an integer uses the operator of the language.
The compiler can give a warning about signs, and a negative value can compare incorrectly. Cast the enumeration:

```cpp
#include "sueve/sueve_unit.hpp"

namespace {

enum Depth { BELOW = -1, SURFACE = 0 };

}  // namespace

TEST(Enumerations, Cast) {
  const unsigned depth = 4294967295U;
  EXPECT_NE(static_cast<int>(BELOW), depth);
}
```

### Static constants

A check takes a reference to each operand. GCC can refuse to link a `static const` member without a definition.
Use `constexpr` or `inline` for the member, or write `+Settings::MAX_PLAYERS` in the check.

### Functions as operands

GCC 13.3 with `-Wall -Wextra` gives a warning for a function operand of `TRUE` and `FALSE`.
It also gives one for `EQ` and `NE` of a function and `nullptr`. Use a function pointer.
`EQ` and `NE` of two functions give no warning.

### Floating-point numbers

- `NEAR` uses `double`. Integers above 2^53 can lose digits, so different integers can be equal.
- `NEAR` passes for equal values, also when `abs_error` is negative.
- `NEAR` always fails when `abs_error` is NaN.
- `FLOAT_EQ` and `DOUBLE_EQ` see infinity as 1 ULP from the largest finite value.
- NaN in an enumeration, in a wrapper or in a user type is not found. The operator of the type gives the result.
- A `long double` with more than 64 bits converts to `double` for the NaN test. This can set the overflow flag.
- Clang with optimization and the default floating-point model can change the NaN bit test into a comparison. Then a check of a signaling NaN can raise `FE_INVALID`. The result of the check stays correct.

### Fast math

sueve finds NaN by its bits, also when the compiler uses fast math.
No automatic test of sueve uses fast math. Manual checks of the NaN tests with MSVC and GCC found no wrong result. Fast math with Clang is not tested.

Do not build sueve itself with fast math. In one review, a median of two samples of the largest `double` was infinite with MSVC `/fp:fast` and GCC `-ffast-math`. Nobody repeated this check.

### Trace lines

See also [Trace lines](checks.md#trace-lines).

- `SCOPED_TRACE` takes one value. sueve has no message builder like `testing::Message()`. Make one string, for example `SCOPED_TRACE("index " + std::to_string(index))`.
- Two `SCOPED_TRACE` on one source line do not compile. The name of the object contains the line number.
- Destroy `sueve::ScopedTrace` objects in the reverse order of their construction. An object that ends in another order, for example on the heap, removes the wrong trace line.
  An object that never ends adds its trace line to all later failures of the same run.
- A trace in a thread that does not run the test cases does nothing. A trace outside a run, for example in a static initializer, also does nothing.
  But its destructor in the thread of the run removes the last trace line of that run. Destroy a trace in the thread and the run that made it.
- The agent reporter shows at most 20 lines for each failed test case. Many trace lines can push the `Reproduce:` line of a property out of that block. Use `--results` to get the full text.
- A nested run does not show the trace lines of the outer run. A trace that starts in a nested run must end in that run.
- An exception that leaves a test case ends its traces first. The failure for the exception has no trace lines.
- The message of a failure is the only place of the trace lines. The results file has no separate field for them.
- sueve writes the trace lines when the failure occurs, in the location style of the main reporter. So the results file and your own reporters get the style of the console or of the agent reporter.
- Only the first line of a trace message has the location and `trace:`. Do not use a line end in a trace message.

### Failures in a nested run

`NO_FATAL_FAILURE` around a nested run does not see the failures of its test cases. Use the exit code.
Around a run that is not nested, it also does not see two groups of failures of a reporter.
These are failures during a failure event, and failures during `on_warning` or `on_error`.

### Failures that a property drops

A property does not report some fatal failures, but `NO_FATAL_FAILURE` counts them. They are of three types:

- The failures of a value printer.
- The failures after an `ASSUME` with a false condition or after a `SKIP()`.
- The failures of the cases that shrinking runs. sueve reports only the failures of the smallest case.

A test can call the run function of a property directly in `EXPECT_NO_FATAL_FAILURE`.
That check can then fail, although the property passes. Let the runner call the property.

## Properties

See also [Properties](properties.md).

### Shrinking

- Shrinking runs at most 1000 more cases for each failed property. A large case can stop shrinking before it is small.
- The smallest case is not always the smallest possible case. Only the pair step changes two choices at the same time, and only in its fixed form. A smaller case that needs other changes of two choices can stay unknown.
  For example, `std::pair<int, int>` with the condition `first > second` can stop at `(1, 0)` or at `(0, -1)`.
- Each case of shrinking replays a changed list of choices. The second run of the smallest case replays its list the same way. After the last choice, each draw gets 0. After 100,000 such draws, the draws get fixed random choices, and sueve does not keep the case.
  A generator loop that no choice can end does not end.
- When the second run of the smallest case passes, sueve reports the failures of its first run with `The property is not deterministic.` The `Reproduce:` line can then give another result.
- A body or a generator with side effects runs once for each case of shrinking.

### Parameter names

sueve finds the names of the parameters in their source text. Some texts give an incorrect name:

- A `<` after a name in a template argument starts a template argument list, also when the name is a number constant.
  Then all names are `argument 1`, `argument 2` and so on. Put the expression in parentheses: `std::array<bool, (N < 2)> flags`.
- A macro with parentheses after the name becomes the name, for example `int value MY_ATTRIBUTE(unused)`. Put such a macro before the type.
- A name that starts with `__`, or with `_` and an upper-case letter, is reserved for the implementation (the compiler and the standard library).
  sueve writes `argument` and the position of the parameter for it, for example `argument 2`. The other parameters keep their names.

### Counterexample

- A crash shows no counterexample. The process ends before sueve prints it.
- In the `Reproduce:` line, `?` replaces each byte of a name that is not A to Z, a to z, 0 to 9 or `_`.
  A negative part removes the other test cases that the `?` also selects. sueve cannot remove a test case whose name gives the same pattern.
  For example, the filter of `Café.Moves` also selects `Cafè.Moves`.
  Each removed test case makes the line longer. The agent reporter can then cut the line, and the cut line is not a correct command.

### Skips and ASSUME

- A `SKIP()` in the body of a property skips it after the first case. The generators of that case already ran.
- `ASSUME` with a true condition outside a property does nothing. Only a false condition there is a failure.

### Generators

- The built-in generators make vectors and strings of 32 elements at most, and floating-point values from -2^20 to 2^20.
  Write a generator of your own for larger values.
- Vectors and optionals are empty at level 6 and deeper. One case has at most 10,000 of their elements, for all arguments together.
- A recursive type ends only through a built-in `std::vector` or `std::optional`.
  A generator of your own that calls itself through a different type must stop by itself. Otherwise, the generation does not end.
- A `std::vector` with an allocator that is not the default one has no generator.
- `std::array<T, 0>` has no generator when the default constructor of `T` is `explicit`.
- A type that the standard library forbids, for example `std::vector<const int>`, stops the compilation in the standard library.
  The error does not come from sueve.
- A generator of your own that is ambiguous or deleted stops the built-in generator of its type.

### Source

- `real()` divides its range into 2^53 steps. In a wide range, many values never come, for example small values in -1e300 to 1e300.
- `real()` never gives -0.0. A generated zero is always +0.0.
- `integer()` accepts integers of 8 to 64 bits. `bool`, character types and larger integers do not compile.
- `real()` accepts only `float` and `double`. `long double` does not compile.
- A seed gives the same values in each build that calculates with `double`. A build that calculates with the x87 unit can give other values.
- With fast math and Clang, sueve can miss a bound of `real()` that is NaN or infinite.

## Value printing

- sueve finds `print_to()` by argument-dependent lookup. Put it in the namespace of the type.
- sueve does not find an `operator<<` that has all of these properties. Its type is in a different namespace. It is in the global namespace. Its declaration is after the header.
- An object that converts to a `char*` prints `NULL` when the pointer is null.
- A visible `operator<<` for an optional type also prints `std::nullopt`.
- `std::monostate` prints its byte, and a member pointer prints its bytes.
- `std::u8string` and the other strings that are not `char` strings print as ranges of characters.
- A range prints 32 elements, then `, ...`.
- A range that you cannot iterate when it is `const` does not print its elements. An example is `std::views::filter`.
- A `char` array prints only up to its first null character.
- A volatile object of a class type uses only a `print_to()` or `operator<<` that accepts a volatile object.
- A volatile enumeration or pointer does not use a `print_to()` that takes `const T&`.
- A volatile object without its own rule prints `<unprintable object>`. Also a volatile member pointer does.
- With libc++, a `long double` prints as a `double`. When it has more bits, it can print rounded, as `inf` or as `0`.
- A range element that is a proxy object converts to the value type of the range only when the value type is arithmetic. If the proxy has its own `print_to()`, sueve uses it. A proxy of an arithmetic value type without a `print_to()` ignores its `operator<<`.
- A proxy element of a class value type uses its own rules, not the rules of the value type. Without a rule of its own, it prints its bytes or `<unprintable object>`.
- With libc++, the elements of a constant `std::vector<bool>` printed as `1` and `0`. The proxy rule must correct this, but no libc++ run checked it yet.
- When sueve prints a value, it calls your `print_to()` and your `operator<<` from compiled library code. Thus MSVC does not show warning C4702 (unreachable code) for a printer that always throws. MSVC can still show the warning in these cases:
  - Link-time code generation (`/GL`, or `CMAKE_INTERPROCEDURAL_OPTIMIZATION`) for sueve and your code.
  - A conversion to a `char*` that always throws.
  - A `begin()`, `end()` or iterator of a range that always throws.

### Text after a check

- A streamed `char` array is safe without a terminator.
- A `char*`, an array of unknown bound and an object that converts to a pointer must have a terminator.
- The same rule applies to an operand that is a `char*`.
- With MSVC, sueve does not use an `operator<<` that has all of these properties. It is in the global namespace. Its declaration is after the header. Its type is in a different namespace. It accepts only exactly `std::ostringstream`.
- An `operator<<` or a manipulator that always throws can give MSVC warning C4702 (unreachable code) in a Release build. An example is `EXPECT_TRUE(ok) << value;`. sueve calls them in your code, not in the library.

## Run

### Exit codes

| Code | Causes that you cannot separate by the code |
| --- | --- |
| 0 | All passed, `--help` or `--list-tests`. Without `--strict`, also a filter that matches nothing. Without `--strict` and `--skip-exit-code`, also all skipped |
| 1 | A failed test case, only a run-level failure, or only a regression with `--fail-on-regression`. Also only a failed gate with `--strict`, or only a results file that sueve cannot write after the run. A run without a failed test case can print no `FAILED` line |
| 2 | An incorrect flag, variable or filter, a left argument, or a registration error. Also a results file that sueve cannot write before the run, or a baseline that sueve cannot use. Also a file of allowed skips that sueve cannot read, and an error in the `RunConfig` |
| 3 | No test cases, no benchmarks with `--bench`, `get_param()` in a fixture without a value, or with MSVC also `abort()` when the crash dialogs are off |
| `N` of `--skip-exit-code` | One or more skipped test cases and no failure, also when all are skipped. Also a test case that calls `exit(N)` |

- `--help` and `--list-tests` can return 0 after a failure before `main()`.
- `--list-tests` still returns 2 for a registration error and 3 for no test cases.
  With `--bench`, it returns 0 when there are test cases but no benchmarks.
- A crash gives the exit code of the operating system or of the runtime library. It can be equal to a code above, also to `N`.
- The results file has the exit code `N`, but no field tells that `N` is the skip exit code.
- In continuous integration, look for the line `[  PASSED  ]` with a number above 0 too, also with `--strict`.
  A test case that calls `exit(0)` ends the process with the code 0, without a summary and without a gate.

### Flags and filter

- Without `--strict`, a filter that matches nothing is not an error.
- A filter can contain only one `-`.
- An incorrect `SUEVE_*` variable is an error, also when a flag sets the same option.
- `--fail-fast` reacts to a failed test case. It does not react to a run-level failure.

### Break on failure

- Of the hosts of sueve, only `WindowsHost` breaks into a debugger. `StdHost` does nothing, so with the default host the flag only flushes the output on other platforms.
- Without an attached debugger, `--break-on-failure` only flushes the output at each failure. GoogleTest breaks in all cases, which can end the process.
- A failure that the host causes in `break_into_debugger()` or in the flush does not break again. The reporters get it as a normal failure.
- A nested run with the flag in a property breaks at each failed case of the search, because the nested run does not know the trials of the outer property.
- sueve decides from the flag of a nested run, not from its host. When a nested run has the flag but its host does not break, the failures that it gives to the outer test case do not break. A fatal suite set-up failure that did not break, for example one from such a nested run, also gives no break for the test cases of the suite.
- A debugger that you attach after the start also gets the break.
- The break is in `WindowsHost::break_into_debugger()`, two or more frames below your check. Go up the call stack to find the check.
- The break comes after the reporters get the failure and the host flushes the output. A run-level failure has no output yet at the break. The agent reporter writes the failure only at the end of the test case, so its text comes after the break.
- A property breaks only at the failures of its shrunk case, after the shrink. The check of the property is then not in the call stack.
- A failure that a reporter causes while it handles a failure does not break. A nested run that the reporter starts there has its own context, so a failure in that nested run can break.
- The flag does not go to a nested run with its own `RunConfig`. A nested `run_all()` without a config uses the flags of the command line, so it also breaks.
- A failure that a nested run gives to the outer test case breaks in the outer run only when the nested run does not use the flag. Then the check is not in the call stack.
- After a fatal failure of a suite set-up, the run breaks one time. The failure that each test case of the suite then gets does not break.
- An exception that a test case does not catch breaks after the stack unwinds, so the `throw` is not in the call stack. To break at the `throw`, turn on the first-chance exception setting of the debugger.
- A failure before the run, for example in the constructor of a static object, does not break. The run shows it as a run-level failure.
- No automatic test checks the break in a debugger. The tests check that the run asks the host to break, and that a run without a debugger does not change.
- `Host::break_into_debugger()` is a virtual function of `Host`. When you use the shared sueve library, build your host DLL with the headers of the same sueve version.

### Strict mode

- The gate counts the checks. It does not know if they are useful: `EXPECT_TRUE(true)` is a usual check.
- `NO_FATAL_FAILURE` is a usual check, also around a statement without a check or with only `SUCCEED()`.
- A check that stops with an exception in its operand does not count.
- A check in a test case that is not the active one does not count for it, for example in a nested run.
- A direct `report_failure()` is not a check.
- In a property, each case counts, also a case without a check in its body. A skipped case does not count.
- A benchmark needs no check, so a test that is written as a `BENCHMARK` can prove nothing.
- The gate does not know a benchmark whose `NDEBUG` state is not recorded, for example a direct `register_test()`.
- A filter that selects too few test cases is not a reason. Only a filter that matches nothing is one.
- `--fail-fast` does not react to a reason of the gate.
- After a stop by `--fail-fast`, the gate does not judge the remaining test cases and repeats. It then fails, also without a reason.
  This is also true when the last test case of the last repeat failed, so that nothing remained.
- The gate changes only the result of `run_all()`. A `main()` that does not return this result hides a failed gate.
- A check in a thread that does not run the test cases does not count. A test case with only such checks has the reason `no_checks`.
- A check in the loop of a benchmark takes some nanoseconds more than in older builds without the strict mode. Record such a baseline again.
- A nested run calls some functions of its host before its own context starts. Their checks count for the outer test case.
  They are `Host::file_system()`, `FileSystem::read()`, `Host::output()`, `OutputSink::supports_color()` and `Host::default_location_style()`.
- A check in `Host::timer()` or `Timer::now_ns()` can count for the test case that runs, for example for a benchmark.
- A gate that passed does not mean that the run passed: a failed test case is not a reason.
- A run that stops early with the exit code 2 or 3 keeps that code. Its gate fails without a reason.
- No flag and no environment variable makes `--strict` the default. Put it in each call.
- A name with a `#`, a line end, or blanks at its start or end cannot be in the file of allowed skips. Only a direct `register_test()` can make such a name.
- A direct `register_test()` can use a dot in a name. Then two test cases can have one full name, and one line allows the skips of both.
- The file has no byte order mark. With one, the first name does not match, and its skip fails the gate.
- Equal paths of the file of allowed skips and of the results are an error. sueve compares only the text of the paths.
  With two different texts for one file, the results replace the list.
  Equal paths are also an error for a list and for a nested run, although they write no results file.
- A list checks the path and `strict`, but does not read the file. A nested run reads it.
- A nested run with `strict` has its own gate. Its reasons change only the exit code of the nested run.
- When sueve cannot read the file, an executable without test cases has the exit code 2, not 3.

### Agent reporter

- An incorrect flag prints the usage without a summary, also with `--reporter=agent`.
  `init()` reads the flags before the run, and a run that does not start prints no summary.
- A property has no `repro:` line. A long counterexample can cut its own `Reproduce:` line. The results file has the full text.
- The `repro:` line has the names as they are. A name that a direct `register_test()` gives, with `*`, `?`, `:` or `-`, can select other test cases.
- The summary counts the results of all repeats. A test case that fails in two repeats counts two times.
- A benchmark result and a regression print no block. A regression with `--fail-on-regression` shows only in the exit code.
- A failure that the output sink causes while the summary prints comes after the summary.
  It changes the exit code 0, or the skip exit code, to 1, but the summary and the results file still show the old code.
- A line end `\r\n` becomes `\n`. A line that is not UTF-8 is cut at the byte limit.
- The `repro:` line has no `--bench` and no `--repeat`. Add them when the failure needs them.
- With more than ten blocks and more than ten gate reasons, two lines start with `... and`. The first counts blocks, the second counts gate reasons.
- A failure message line that ends with ` [cut]` gets no second mark when sueve cuts after it.

### CTest discovery

These limits apply to [`sueve_discover_tests()`](running.md#one-ctest-test-for-each-test-case):

- The filter of a CTest test is the filter of the `Reproduce:` line. It has `?` for each byte of a name that is not A to Z, a to z, 0 to 9 or `_`.
  A test case whose name gives the same pattern also runs in that CTest test. For example, the CTest test of `Special.Dash-colon` also runs `Special.Dash:colon`.
- Two test cases with one full name, for example `A.B` with the name `C` and `A` with the name `B.C`, give two CTest tests with one name.
- A name with `[` or `]`, or a name that ends with `\`, can break the CMake list in the `TEST_LIST` variable.
- An executable without test cases returns 3 for the list, so the discovery fails.
- Each CTest test starts the executable again. Static objects and suite hooks run one time for each test case, and each test case prints its own `Note: filter =` line.
- Flags in `EXTRA_ARGS` apply to one test case at a time. `--fail-fast` and `--shuffle` have no effect on the other CTest tests.
  With `--results=FILE`, each test case writes the same file, and the last one stays.
- A flag in `EXTRA_ARGS` that selects test cases, for example `--bench`, can remove the test case from its CTest test. The CTest test then passes and runs no test case.
  Put the same flag in `DISCOVERY_EXTRA_ARGS`, so that the list and the CTest tests select the same test cases.
- CMake lists change some values in `EXTRA_ARGS`, `DISCOVERY_EXTRA_ARGS` and `PROPERTIES`:
  - A value that ends with `\` joins with the next value.
  - A value with a `[` and no `]` after it joins with the values that follow it.
  - An option with only one empty value gets no value.
- `TEST_PREFIX` and `TEST_SUFFIX` are text. Do not use generator expressions in them.
- The function does not use the `CROSSCOMPILING_EMULATOR` property of the target. The list and each CTest test start the executable directly.
- Do not put `--skip-exit-code` in `EXTRA_ARGS`. It replaces the code of `SKIP_EXIT_CODE`, but CTest still expects that code, so a skip shows as a failure. Use `SKIP_EXIT_CODE`.
- With `--reporter=agent` in `DISCOVERY_EXTRA_ARGS`, the list ends with a summary line, and the discovery fails.

### Crashes

sueve does not catch crashes. After a crash, the last `[ RUN      ]` line shows the test case. No summary follows.
[`sueve_discover_tests()`](running.md#one-ctest-test-for-each-test-case) runs each test case in its own process, so a crash stops only one test case.

With `--reporter=agent`, a crash leaves no line for the test case that crashed, and its failures are lost.
The output then has no summary. Run the test executable again with the console reporter to find the test case.

### std::exit in a test case

A test case that calls `std::exit()` ends the process. The exit code is the value of the call.
No summary and no gate follow, and the results file stays `incomplete`.

### After the run

- A failure after the end of `run_all()` is lost. sueve prints nothing, and the exit code does not change.
  This is also true for a failure in an exit function or in the destructor of a static object.
  When the program starts one more run, that run reports such a failure as a run-level failure.
- Do not call `run_all()` from an exit function that you register before the static objects of sueve exist.
  sueve destroys its objects first. When the list of test cases is destroyed, the run returns exit code 2 and runs nothing.
  It writes `sueve: error: sueve destroyed the list of test cases before this run. No test cases ran.` to the standard error stream.
  The process does not get this exit code. To give it, call `std::_Exit()` with the result of `run_all()`.
  The shared library on Windows destroys its objects after the exit functions of the program. There, such a run finds its test cases.
  sueve does not find the other destroyed objects, for example the default host and the configuration of `init()`. A run that uses them can crash.
- sueve never frees some memory: the names of the files of failures and skips, the records of `NDEBUG`, and its contexts.
  A static object can then use them in its destructor. A leak check at the exit, for example `_CrtDumpMemoryLeaks()`, lists these blocks.

## Reporters and nested runs

See also [Reporters and hosts](reporters_and_hosts.md).

- A reporter must not throw an exception. The same rule applies to an output sink, a timer and a file system.
- A `TestCase` pointer stays valid until the registry is destroyed at process exit. Do not use it in static destructors.
- A `TestCase` pointer does not identify a test case across runs.
- Registration during a run has no effect on that run. `init()` and changes of the `RunConfig` have no effect on it.
- A failure in a suite or test event becomes a run-level failure. sueve sends it at the end of the repeat.
- sueve counts a failure that a reporter causes during a failure event, but sends no event for it.
- In a nested run, a failure in `on_run_start`, `on_iteration_end` or `on_run_end` gives its exit code 1. The outer context does not receive it.
- A reporter of a nested run can cause a failure during a failure event, `on_warning` or `on_error`. The outer context also receives it.
- The outer context also receives a failure that the output sink of a nested run causes while the gate prints.
- The outer context is the test case, the suite hook or the run that called the nested run.

## Benchmarks

See also [Benchmarks](benchmarks.md).

- A failed check in the loop gives one failure for each iteration of the sample. A sample can have millions of iterations.
  Use `ASSERT_*` in the loop, or put the check after the loop.
- After `keep_running()` returns `false`, it always returns `false`. A second loop in the same body does not run.
- The timer of the host must give nanoseconds. A timer in a different unit gives incorrect times.
  With a larger unit, for example microseconds, sueve can increase the iterations up to 1,000,000,000. The benchmark can then seem to stop.
- `do_not_optimize()` writes one shared variable. Calls on more than one thread at the same time are a data race. Call it on one thread.
- With 5 samples, the interval is the minimum to the maximum. It contains the true median with a probability of only 93.75 %.
  Use 6 or more samples for 95 %.
- sueve measures the time of the complete loop. A very short body also measures the loop and the timer.

## Results file

- sueve makes no folders. The folder of the results file must exist.
- After an error in a flag or a variable, and for `--help`, sueve writes no file. An old file stays.
- No environment variable sets the path.
- sueve writes the file two times: an `incomplete` file before the run and the results after it. The old bytes are lost.
- A crash during the second write leaves a damaged file. A crash before it leaves the `incomplete` file.
- After an error in the second write, the file can be empty, `incomplete` or damaged. The exit code in the file can be incorrect.
- sueve keeps all results in memory until the end of the run. A run with many repeats needs more memory.
- A list and a nested run write no file. An empty path is an error for them too.
- When the start of the results file fails, a run with no test cases has the exit code 2, not 3.
- The seed of a run that stops before `on_run_start` is the seed of the `RunConfig`. It is `0` when you set no seed.
- `ndebug` is `false` when one or more benchmarks of the executable have no `NDEBUG`. The filter does not change it.
- `ndebug` is `null` in an executable without benchmarks.
- sueve uses a relative path two times. A test that changes the current folder moves the second file, and the first stays `incomplete`.
  There is no error. Use an absolute path.
- When the first write cannot open the file, and for an empty path or a null file system, an old file stays.
  When only a part of the first write succeeds, the file can be empty or damaged.
- A file system can report a failure in the second write. The exit code 0, or the skip exit code, then becomes 1, but the file has the old code.
- A file system must not call `run_all()`.
- An error message has the bytes of the path. On Windows, a path that is not ASCII can give text that is not UTF-8.
- A test case that calls `std::exit()` ends the process. The file then stays `incomplete`.
- Each `file` is the full path that the compiler gives. It can contain the name of a user or a folder. See [Folders in the file names](results.md#folders-in-the-file-names).
- CMake writes the text of `compiler` when it configures the build folder. After a compiler update, configure the build folder again.
  Otherwise, the file keeps the old text, and a baseline comparison uses it.

## Baseline

- sueve compares the compiler, the pointer size and `NDEBUG` with the baseline. It does not compare the machine.
  When one of them is different, sueve gives one warning and compares nothing.
  With `--fail-on-regression`, no test case then runs and the exit code is 2. A compiler update can thus stop the check.
- A benchmark that the baseline does not have is `NEW`. It does not fail the run, also with `--fail-on-regression`.
  A new name of a benchmark thus removes its comparison.
- With `--fail-on-regression`, a baseline without a benchmark that sueve can compare is an error. The exit code is 2.
  Benchmarks with other names are sufficient: then there is no error.
- Without `--strict`, a filter that matches nothing gives the exit code 0, also with `--fail-on-regression`.
  A baseline that sueve cannot use still gives the exit code 2.
- A positive `--bench-threshold` that is too small for a `double` is an error, for example `1e-400`.
- The last repeat in the baseline file counts.
- A benchmark that did not pass, has no measurement or has a number that is not finite, is not in the baseline.
- Names with bytes that are not UTF-8 can become equal in the file. sueve then does not compare these benchmarks.
- A change that is equal to the threshold is not a regression. Intervals that touch overlap.
  The rounding of `double` can move such a change above the threshold. An example is 0.3 ns to 0.33 ns with 10 percent.
- A `bench_threshold` that is positive infinity or NaN stops each run, also a run that compares nothing.
  A value below 0 becomes 0, also negative infinity.
- With a threshold of 100 percent or more, no benchmark is `FASTER`.
- A benchmark with a minimum above 0 is slower than a baseline with the minimum 0.
- The largest change is `1e300`. A larger change has this value.
- `--fail-fast` does not react to a regression.
- With `--fail-on-regression`, equal paths of the baseline and of the results are an error, and sueve writes no file.
  This is also true for a list and for a nested run, although they write no file.
  sueve compares only the text of the paths. `base.json` and `./base.json` are different texts, so there is no error.
  On Windows, the same is true for paths with a different case or different separators.
- Without `--fail-on-regression`, the baseline and the results can be one file. Then each run that writes its results replaces the baseline.
  A run that stops early, for example with a baseline error, replaces it with a file without benchmarks.
- A list does not read the baseline file. A nested run reads it and compares.
- A nested run cannot read a baseline that the outer run uses for its results: the file is then `incomplete`. Use two files.
- When sueve cannot read the baseline, an executable without benchmarks has the exit code 2, not 3.
- sueve refuses a damaged baseline completely, also when only one result is damaged. A result is damaged when it has one of these:
  - a status that is not `passed`, `failed` or `skipped`;
  - for a passed benchmark: a negative time, a median of 0, or times that are not in the order minimum, low, median, high, maximum.
- A `kind` that sueve does not know is not an error. sueve ignores such a result.
- The JSON text of the baseline has these limits. Each one gives an error:

| Limit | Value |
| --- | --- |
| Size | 256 MiB |
| Depth of objects and arrays | 64 |
| Values, where each key of an object also counts | 32 Mi (33,554,432) |
| Byte order mark at the start | Not permitted |
| Two equal keys in one object | Not permitted |
| An escaped surrogate without its pair, for example `"\ud800"` | Not permitted |

## Inventory of the gate

These limits apply to the check `inventory` of the gate and to `sueve_inventory_diff`. See [Inventory](development.md#inventory).

- The gate compares only `sueve_tests` and `sueve_public_tests`, and only with `CONFIG=Debug`. The other executables and configurations are not compared.
- Only a full pass of Debug keeps its results. A base without kept results gives a note, and the gate compares nothing.
  This is true for each commit of `main` before the inventory.
- The base is the newest commit of `main` that the branch has. A rebase changes the base.
- The name of a test case is its suite and its name. A renamed test case, or a test case in another suite, is a removed test case.
- A typed test and a `TEST_P` have an index in their names, for example `Fixture/2.Name` and `Prefix/Fixture.Name/2`. When a type or a value is removed or moves, the indexes change.
  Then the tool can name the wrong test case as removed, and compare the checks of two different types or values.
- The tool does not compare the kind. A `TEST` that becomes a `PROPERTY` with the same name is the same test case.
- A new test case is not a change. A new test case does not make up for a removed test case.
- Only a test case that passed in the base and in the change can have fewer checks.
  A test case that fails in the change fails the gate.
- The number of checks of each test case counts, not the sum. A check that moves to another test case is fewer checks.
- A check that becomes weaker and keeps its number is not found, for example `EXPECT_TRUE(true)` in place of `EXPECT_EQ(a, b)`.
- A number of checks that changes from run to run can give fewer checks without a change, for example a loop that depends on the seed or a time.
  The test cases of sueve had the same numbers in three runs with different seeds.
- The tool reads only the last iteration of each file.
- Two test cases with the same name are matched in the order of the file.
- The tool needs the fields `checks` and `succeeds`. A results file from before the strict mode is damaged for the tool.
- Runs with different filters cannot be compared. The tool then gives the exit code 3, and the change needs the user.
- The tool also gives the exit code 3 for a base results file that it cannot open, or that is not valid JSON, damaged, incomplete or in another format.
  So the first gate after a change of the results format compares nothing, and the change needs the user.
- The kept results files of each recorded tree stay in `.git/sueve-gate/results/`. Together they are about 0.6 MB for each tree. The gate does not remove old ones.
- The kept results files have the absolute paths of the source files.
- GitHub merges a pull request with a new commit. The kept results apply to it only when it has the tree of the gated branch. When `main` of GitHub got other commits before the merge, the next gate compares nothing and gives a note.
- The JSON text of the files has the same limits as the [Baseline](#baseline).

## Files

These limits apply to `StdFileSystem`.

- `write()` first removes the old bytes. After an error, the file can be empty or incomplete.
- `read()` gives an error for a file that has fewer bytes than its end position, for example in `/sys`.
- `read()` and `write()` refuse a path with a null character in it. They do not open a file.
- `read()` keeps all bytes in memory. A file that is larger than 256 MiB is an error.
- `read()` refuses a file with an end position above 256 MiB before it reads the bytes.
- Some larger files have no end position, or a smaller one. `read()` refuses such a file only after it reads 256 MiB.
- When the seek to the end of the file fails, `read()` reads the file as a file without an end position.
- A file that `read()` starts to read can fill the memory. Then `read()` throws `std::bad_alloc`, or the process ends.
- Only the tests on Linux read a file of 256 MiB. On other platforms, the tests use a smaller maximum. On Linux, one test reads a sparse file of 256 MiB, and in one test `read()` refuses a file with one more byte.
- On Linux, these two tests need a build folder with sparse files. Without sparse files, each test writes 256 MiB. The test that reads the file needs up to 512 MiB of memory.
- The tests of a file that grows or has no end position use a stream of the test. Only Linux also tests a real file without an end position.
- `read()` can refuse a file after it reads the first 64 KiB. Only the tests that replace the file with a stream cause this refusal.
- `write()` has no maximum size. It can make a file that is too large for `read()`.
- On Windows, the tests need a build folder that supports locked bytes and files that only one handle can open.
- With MSVC, a read error in a pipe looks like its end. `read()` then returns the first part.
- With libc++, the same is true for each file without an end position. The tests of the files did not run with libc++.
- With the UCRT of sueve, `setlocale()` with a UTF-8 locale changes the encoding of the paths. The encoding of `argv` stays the same.
- On Windows, a path that is longer than the system permits is an error. The usual maximum is 259 characters.
- On Windows, the tests of `StdFileSystem` need a build folder with a short path and only ASCII characters.
- On Windows, the tests need one UCRT for sueve and the test executable.
- On Linux, the tests need `/proc`, `/sys`, `/dev/full` and a build folder that accepts file names that are not UTF-8.
- Do not run one test executable of sueve two times at the same time. Both runs use the same files.

## Designated initializers

Some members of the structs of sueve have no default value, for example `TestCase::location` and `TestResult::failures`.
This applies to each public struct of sueve, for example `TestCase`, `TestResult`, `Failure`, `RunInfo`, `RunSummary`, `SuiteInfo`, `SuiteResult`, `Artifact`, `BenchResult`, `PropertyArgument` and `PropertyResult`.
Clang with `-Wextra` gives `-Wmissing-designated-field-initializers` when a designated initializer omits such a member.
Name the member with `.member = {}`, or set the members of a default object:

```cpp
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"

const sueve::TestCase ADD{
    .suite = "Math", .name = "Add", .location = {}, .suite_hooks = {}};

sueve::TestResult passed_result() {
  sueve::TestResult result;
  result.test_case = &ADD;
  return result;
}
```

## Windows

- sueve sets the code page of the console to UTF-8. At the end, it sets the previous code page again.
- A crash, `abort()` or Ctrl+C leaves the console at UTF-8.
- `setlocale(LC_ALL, "")` with a locale that does not use UTF-8 changes the output bytes.
- `std::cout` writes CRLF line ends to a file or a pipe.
- The detection of a console and the code page have no automatic test.

## Other platforms

- sueve cannot see a terminal there, so `auto` turns colour off.
- With the Android NDK, sueve and its tests compile and link. The tests did not run on a device or an emulator.
- One time, the tests of the NDK for x86_64 ran in Linux, without the files of the build folder.
  There, the test of `std::vector<bool>` in the value printer failed. A later change prints a proxy element as the value type, but the tests did not run there again.
  The test of `long double` failed, because a `long double` has 128 bits there. See [Value printing](#value-printing).
- The test of the number locale uses a C locale with a decimal comma only when the platform has one.
- On macOS, CI builds sueve with Apple Clang and runs its tests. The checks `process` and `compile` are optional there, so macOS is not fully verified.
- On macOS, the early-exit checks fail. In these checks, a function of `std::atexit()` starts a run after `main()`. On macOS, the list of test cases still exists then, so the run passes. sueve shows its error for this case only on other platforms.
- For Clang, ARM64, 32-bit platforms and macOS, see [Supported compilers](configuration.md#supported-compilers).
