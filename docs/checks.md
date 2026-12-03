# Checks

[User guide](README.md)

Each check has two forms:

| Form | When the check fails |
| --- | --- |
| `EXPECT_*` | It records a failure. The function continues |
| `ASSERT_*` | It records a fatal failure. The function returns |

Use `ASSERT_*` when the next lines need the result, for example a pointer that must not be null:

```cpp
#include "sueve/sueve_unit.hpp"

namespace {

const int* find_score(bool known) {
  static const int score = 10;
  return known ? &score : nullptr;
}

}  // namespace

TEST(Score, IsKnown) {
  const int* const score = find_score(true);
  ASSERT_NE(score, nullptr);
  EXPECT_EQ(*score, 10);
}
```

Each check evaluates each argument one time.

## All checks

Put `EXPECT_` or `ASSERT_` before the name.

| Check | It passes when |
| --- | --- |
| `TRUE(condition)` | The condition converts to `true` |
| `FALSE(condition)` | The condition converts to `false` |
| `EQ(a, b)` | `a == b` |
| `NE(a, b)` | `a != b` |
| `LT(a, b)` | `a < b` |
| `LE(a, b)` | `a <= b` |
| `GT(a, b)` | `a > b` |
| `GE(a, b)` | `a >= b` |
| `STREQ(a, b)` | The C strings have the same characters |
| `STRNE(a, b)` | The C strings have different characters |
| `FLOAT_EQ(a, b)` | The `float` values are 4 ULPs or less apart |
| `DOUBLE_EQ(a, b)` | The `double` values are 4 ULPs or less apart |
| `NEAR(a, b, abs_error)` | The distance between `a` and `b` is `abs_error` or less |
| `THAT(value, matcher)` | The matcher accepts the value |
| `NO_FATAL_FAILURE(statement)` | The statement adds no fatal failure |

An ULP is the distance from a value to the next value of its type.

These macros have no prefix:

| Macro | Effect |
| --- | --- |
| `SUCCEED()` | It only counts as a check. It shows your intent |
| `ADD_FAILURE()` | A failure. The function continues |
| `FAIL()` | A fatal failure. The function returns |
| `SKIP(reason)` | The test case is skipped. The function returns |
| `SCOPED_TRACE(message)` | Each failure in the scope shows the message. See [Trace lines](#trace-lines) |

## Conditions

```cpp
#include "sueve/sueve_unit.hpp"

TEST(Conditions, Pass) {
  const int lives = 3;
  EXPECT_TRUE(lives > 0);
  EXPECT_FALSE(lives > 5);
}

TEST(Conditions, Fail) {
  const int lives = 0;
  EXPECT_TRUE(lives > 0);
}
```

```text
conditions_test.cpp(11): error: Value of: lives > 0
  Actual: false
Expected: true
```

## Comparisons

```cpp
#include <string>

#include "sueve/sueve_unit.hpp"

TEST(Comparisons, Pass) {
  const int score = 10;
  EXPECT_EQ(score, 10);
  EXPECT_NE(score, 11);
  EXPECT_LT(score, 11);
  EXPECT_LE(score, 10);
  EXPECT_GT(score, 9);
  EXPECT_GE(score, 10);
}

TEST(Comparisons, Integers) {
  const unsigned size = 0;
  EXPECT_GT(size, -1);
}

TEST(Comparisons, Strings) {
  const std::string name = "door";
  EXPECT_EQ(name, "door");
}

TEST(Comparisons, Fail) {
  const int score = 10;
  EXPECT_EQ(score, 11);
  EXPECT_LT(score, 5);
}
```

```text
comparisons_test.cpp(27): error: Expected equality of these values:
  score
    Which is: 10
  11
comparisons_test.cpp(28): error: Expected: (score) < (5), actual: 10 vs 5
```

- Two integers compare by their mathematical values, also with different signs.
- Other operands use the operator of their types. The result must convert to `bool`.
- When a number is NaN, only `NE` passes.
- Two C strings compare as pointers. Use `STREQ` to compare the characters.
- Two arrays that are not `char` arrays do not compile. Compare `std::array` values.
- For a null pointer, use `nullptr`. A comparison of a pointer with `NULL` does not compile.

## C strings

```cpp
#include "sueve/sueve_unit.hpp"

namespace {

const char* level_name() { return "forest"; }
const char* no_name() { return nullptr; }

}  // namespace

TEST(Strings, Pass) {
  EXPECT_STREQ(level_name(), "forest");
  EXPECT_STRNE(level_name(), "desert");
  EXPECT_STRNE(no_name(), "");
  EXPECT_STREQ(no_name(), nullptr);
}

TEST(Strings, Fail) { EXPECT_STREQ(level_name(), "desert"); }
```

```text
strings_test.cpp(17): error: Expected equality of these values:
  level_name()
    Which is: "forest"
  "desert"
```

A null pointer is equal only to a null pointer.

## Floating-point numbers

```cpp
#include "sueve/sueve_unit.hpp"

TEST(Floats, Pass) {
  EXPECT_FLOAT_EQ(0.1F + 0.2F, 0.3F);
  EXPECT_DOUBLE_EQ(0.1 + 0.2, 0.3);
  EXPECT_NEAR(9.79, 9.81, 0.05);
}

TEST(Floats, Fail) {
  const double gravity = 9.5;
  EXPECT_NEAR(gravity, 9.75, 0.125);
}
```

```text
floats_test.cpp(11): error: The difference between gravity and 9.75 is 0.25, which exceeds 0.125, where
gravity evaluates to 9.5,
9.75 evaluates to 9.75, and
0.125 evaluates to 0.125.
```

- `NEAR` uses `double` values. It also passes for equal infinities.
- NaN never passes these three checks, also as `abs_error`.
- `+0` is equal to `-0`.

## Add text to a message

Add text to a check with `<<`. sueve builds the text only when the check fails:

```cpp
#include "sueve/sueve_unit.hpp"

TEST(Messages, ShowTheIndex) {
  const int index = 4;
  EXPECT_EQ(index % 2, 1) << "index " << index << " is even";
}
```

```text
messages_test.cpp(5): error: Expected equality of these values:
  index % 2
    Which is: 0
  1
index 4 is even
```

- `<<` accepts each type that has an `operator<<` for a standard stream. It does not use `print_to()`.
- Numbers in messages use the classic locale, so the decimal sign is always a point.
- A null `char*` prints `NULL`.

## Matchers

`THAT` uses a matcher. sueve contains no matchers in this version. You write them:

```cpp
#include <ostream>

#include "sueve/sueve_unit.hpp"

namespace {

class IsBetween {
 public:
  IsBetween(int low, int high) : _low(low), _high(high) {}

  bool matches(int value) const { return _low <= value && value <= _high; }
  void describe(std::ostream& os) const {
    os << "is between " << _low << " and " << _high;
  }

 private:
  int _low;
  int _high;
};

}  // namespace

TEST(Matchers, Pass) { EXPECT_THAT(5, IsBetween(1, 9)); }

TEST(Matchers, Fail) {
  const int health = 120;
  EXPECT_THAT(health, IsBetween(0, 100));
}
```

```text
matchers_test.cpp(27): error: Value of: health
Expected: is between 0 and 100
  Actual: 120
```

A matcher for the type `T` needs two `const` functions:

| Function | What it does |
| --- | --- |
| `matches(value)` | It accepts a `const T&` and returns a value that converts to `bool` |
| `describe(os)` | It writes the expected property to a `std::ostream&` |

The concept `sueve::matcher<M, T>` tests these rules at compile time.

## Fatal failures in functions

`ASSERT_*` returns only from its own function. The caller continues.
Use `ASSERT_NO_FATAL_FAILURE` to stop the caller too:

```cpp
#include "sueve/sueve_unit.hpp"

namespace {

void require_positive(int value) { ASSERT_GT(value, 0); }

}  // namespace

TEST(Helpers, Pass) { EXPECT_NO_FATAL_FAILURE(require_positive(1)); }

TEST(Helpers, Fail) {
  ASSERT_NO_FATAL_FAILURE(require_positive(-1)) << "first call";
  ADD_FAILURE() << "this line does not run";
}
```

```text
helpers_test.cpp(5): error: Expected: (value) > (0), actual: -1 vs 0
helpers_test.cpp(12): error: Expected: require_positive(-1) doesn't generate new fatal failures in the current thread.
  Actual: it does.
first call
[  FAILED  ] Helpers.Fail (0 ms)
```

`sueve::has_fatal_failure()` tells if the current test case has a fatal failure.
`sueve::fatal_failure_count()` gives the number. They are in `sueve/sueve_core_context.hpp`:

```cpp
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

void require_even(int value) { ASSERT_EQ(value % 2, 0); }

}  // namespace

TEST(Helpers, UseTheState) {
  require_even(4);
  if (sueve::has_fatal_failure()) {
    return;
  }
  EXPECT_EQ(sueve::fatal_failure_count(), 0);
}
```

In a suite hook, these functions use the failures of that hook. They give `false` and 0 in other places outside a test case.

`ASSERT_*`, `FAIL()` and `SKIP()` compile only in functions that return `void`.
A constructor or destructor cannot contain them directly. Call a `void` function from there, or use `set_up()`.

## Trace lines

A helper function can fail for many callers. Use `SCOPED_TRACE` to show which caller it was:

```cpp
#include "sueve/sueve_unit.hpp"

namespace {

void expect_positive(int value) { EXPECT_GT(value, 0); }

}  // namespace

TEST(Traces, ShowTheCaller) {
  {
    SCOPED_TRACE("first call");
    expect_positive(1);
  }
  {
    SCOPED_TRACE("second call");
    expect_positive(-1);
  }
}
```

```text
traces_test.cpp(5): error: Expected: (value) > (0), actual: -1 vs 0
traces_test.cpp(15): trace: second call
```

- A trace line has the file and the line of the `SCOPED_TRACE`, the word `trace:` and the message. Its location uses the style of the console or of the agent reporter.
- The trace starts at the `SCOPED_TRACE` and ends at the end of its scope. An `ASSERT_*` that returns from the function of the trace also ends the trace.
- Each failure in the scope gets the trace lines, also a failure in a called function.
- With more than one trace, the innermost trace line comes first.
- The message accepts each value that `<<` on a check accepts. See [Add text to a message](#add-text-to-a-message).
- The trace lines are part of the message text. The console, the agent reporter and the results file show them.
- A property adds its counterexample after the trace lines.
- A skip in a test case does not get trace lines. A `SKIP()` outside a test case is a failure, so it gets them.

`SCOPED_TRACE` makes a `sueve::ScopedTrace` object. Make the object yourself to give another file and line:

```cpp
#include "sueve/sueve_unit.hpp"

TEST(Traces, UseAnObject) {
  const sueve::ScopedTrace trace("level_data.txt", 12, "level 3");
  EXPECT_EQ(2 + 1, 3);
}
```

## Explicit results

```cpp
#include "sueve/sueve_unit.hpp"

namespace {

void check_state(int state) {
  switch (state) {
    case 0:
      SUCCEED();
      break;
    case 1:
      ADD_FAILURE() << "state 1 is old";
      break;
    default:
      FAIL() << "state " << state << " is not known";
  }
}

}  // namespace

TEST(States, Pass) { check_state(0); }

TEST(States, Old) { check_state(1); }

TEST(States, NotKnown) { check_state(2); }
```

```text
states_test.cpp(11): error: Failed
state 1 is old
```

```text
states_test.cpp(14): error: Failed
state 2 is not known
```

## Skips

`SKIP(reason)` stops the function and marks the test case as skipped.
A skip does not change the exit code, unless you set a [skip exit code](running.md#skip-exit-code):

```cpp
#include "sueve/sueve_unit.hpp"

namespace {

bool has_gpu() { return false; }

}  // namespace

TEST(Render, Clear) {
  if (!has_gpu()) {
    SKIP("no GPU") << "set up a GPU to run this test case";
  }
  EXPECT_TRUE(has_gpu());
}
```

```text
[ RUN      ] Render.Clear
render_test.cpp(11): Skipped
no GPU
set up a GPU to run this test case
[  SKIPPED ] Render.Clear (0 ms)
```

- Give a reason that converts to `std::string_view`, for example a string literal.
- `SKIP()` in `set_up()` skips the body.
- In a function that the body calls, `SKIP()` returns only from that function.
- A test case with a skip and a failure is failed.
- The first skip of a test case gives the reason and the location.
- `SKIP()` outside a test case is a fatal run-level failure.
- With `--skip-exit-code=N`, a run with a skip and no failure returns `N`. CTest can then show the executable as skipped.
  `sueve_discover_tests()` sets this code for each test case, so CTest shows each skipped test case.

## Checks outside a test case

You can also use checks before `main()`, in a suite hook or in a reporter.
There, a failure is usually a run-level failure: sueve prints it, and the exit code is 1.
These cases are different:

- A failure in the reporter event `on_assertion_failed` belongs to the test case. sueve does not print it.
- sueve does not print a failure in the reporter event `on_run_level_failure`.
- A run that stops with the exit code 2 or 3 keeps that code.
- `--list-tests` does not print failures from before `main()`.

## Your own checks

`sueve::report_failure()` records a failure from your own function. Give it the location of the caller:

```cpp
#include <source_location>

#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

void expect_even(int value, const std::source_location& location =
                                std::source_location::current()) {
  if (value % 2 != 0) {
    sueve::report_failure(location, false, "The value is odd.");
  }
}

}  // namespace

TEST(Numbers, AreEven) {
  expect_even(2);
  expect_even(3);
}
```

```text
numbers_test.cpp(19): error: The value is odd.
```

The second argument tells if the failure is fatal. The function does not return from your code: you write the `return`.
