# Test cases

[User guide](README.md)

## TEST

`TEST(Suite, Name)` starts a test case. The body follows the macro:

```cpp
#include "sueve/sueve_unit.hpp"

TEST(Integers, Add) { EXPECT_EQ(2 + 3, 5); }

TEST(Integers, Multiply) { EXPECT_EQ(2 * 3, 6); }
```

Each test case registers before `main()` starts. You do not add it to a list.

### Names

- Use C++ identifiers without `_`, for example `Integers` and `Add`.
- Use each full name only one time in a program.
- Use one fixture for all test cases of a suite. Do not mix `TEST` and `TEST_F` in one suite.

| Mistake | Result |
| --- | --- |
| Equal full names in one namespace of one module | Compile error or link error |
| Equal full names in two namespaces | Registration error: exit code 2, and no test case runs |
| Two fixtures in one suite, or `TEST` and `TEST_F` | Registration error: exit code 2, and no test case runs |
| Empty name | Compile error |
| `TEST_F` with a name in a namespace, for example `engine::Door` | Compile error. Use an alias or a `using` declaration |

A name can also be a macro, for example `ERROR` from `<windows.h>`. sueve keeps the written name.

These rules also apply to `BENCHMARK` and `PROPERTY`. A benchmark and a property use the fixture of `TEST`.
So they can be in a suite with `TEST`, but not in a suite with `TEST_F`.

## Other kinds of test cases

| Macro | Kind | Page |
| --- | --- | --- |
| `TEST`, `TEST_F` | `Kind::UNIT` | This page |
| `TEST_P` | `Kind::UNIT` | [Parameterized tests](parameterized_tests.md) |
| `TYPED_TEST` | `Kind::UNIT` | [Typed tests](typed_tests.md) |
| `PROPERTY` | `Kind::PROPERTY` | [Properties](properties.md) |
| `BENCHMARK` | `Kind::BENCH` | [Benchmarks](benchmarks.md) |

All kinds run in a usual run. A benchmark then runs one time. `--bench` runs only the benchmarks.

## TEST_F

`TEST_F(Fixture, Name)` gives a fixture to the test case. The fixture name is also the suite name.
A fixture is a class that derives from `sueve::Test`:

```cpp
#include <vector>

#include "sueve/sueve_unit.hpp"

namespace {

class Inventory : public sueve::Test {
 protected:
  void set_up() override { add(1); }
  void tear_down() override { _items.clear(); }

  void add(int item) { _items.push_back(item); }
  const std::vector<int>& items() const { return _items; }

 private:
  std::vector<int> _items;
};

}  // namespace

TEST_F(Inventory, StartsWithOneItem) { EXPECT_EQ(items().size(), 1); }

TEST_F(Inventory, Grows) {
  add(2);
  EXPECT_EQ(items().back(), 2);
}
```

- Each test case gets a new fixture object. Test cases share only static members.
- A test case can use the public and protected members of its fixture. It cannot use the private members.
- You can derive a fixture from a different fixture. If it overrides `set_up()`, call the `set_up()` of the base class there.

## Lifecycle

```mermaid
flowchart TD
  suite_up["set_up_test_suite()"] --> construct
  subgraph each ["For each test case of the suite"]
    construct["Construct the fixture"] --> set_up["set_up()"]
    construct -. "fatal failure or SKIP" .-> tear_down
    set_up --> body["Test body"]
    set_up -. "fatal failure or SKIP" .-> tear_down
    body --> tear_down["tear_down()"]
    tear_down --> destroy["Destroy the fixture"]
  end
  destroy --> suite_down["tear_down_test_suite()"]
  suite_up -. "fatal failure: no test case runs" .-> suite_down
```

| Event | Result |
| --- | --- |
| Fatal failure or `SKIP()` in a function that the constructor calls | `set_up()` and the body do not run. `tear_down()` runs |
| Fatal failure or `SKIP()` in `set_up()` | The body does not run. `tear_down()` runs |
| Failure that is not fatal | The test case continues. Its result is failed |
| Exception from the constructor | No other step runs. The result is failed |
| Fatal failure in `set_up_test_suite()` | No test case of the suite runs, and all fail. With `--fail-fast`, only the first fails. `tear_down_test_suite()` runs |

## Suite hooks

A suite can do expensive work one time. Write one or both of these static functions in the fixture:

```cpp
#include <string>

#include "sueve/sueve_unit.hpp"

namespace {

class Shader : public sueve::Test {
 public:
  static void set_up_test_suite() { _source = "void main() {}"; }
  static void tear_down_test_suite() { _source.clear(); }

 protected:
  static const std::string& source() { return _source; }

 private:
  static inline std::string _source;
};

}  // namespace

TEST_F(Shader, HasSource) { EXPECT_FALSE(source().empty()); }

TEST_F(Shader, HasMain) {
  EXPECT_NE(source().find("main"), std::string::npos);
}
```

- A hook must be one static `void` function without parameters. Make it public or protected.
- A private or overloaded hook does not compile.
- You can use checks in hooks. A failure in a hook is a run-level failure, so the exit code is 1.
- A failure that is not fatal in a hook does not change the result of a test case.
- `SKIP()` in a hook is a fatal failure. It does not skip the suite.
- With `--repeat`, the hooks run in each repeat.

## Order

Suites run in the order of their first test case. The test cases of a suite run in registration order.
In one source file, this order is the source order. Across source files, the linker gives the order.
`--shuffle` changes the order, but it keeps the test cases of a suite together.

Write test cases that do not depend on the order.

## Exceptions in test code

With `SUEVE_EXCEPTIONS` on, an exception that leaves a step is a fatal failure of that step.
The steps are the constructor, `set_up()`, the body, `tear_down()` and the suite hooks:

```cpp
#include <stdexcept>

#include "sueve/sueve_unit.hpp"

namespace {

void load_scene() { throw std::runtime_error("no scene file"); }

}  // namespace

TEST(Scene, Loads) { load_scene(); }
```

```text
[ RUN      ] Scene.Loads
unknown file: error: C++ exception with description "no scene file" thrown in body().
[  FAILED  ] Scene.Loads (0 ms)
```

sueve does not catch crashes, for example an access violation or `abort()`. The process ends.
A fixture destructor that throws also ends the process.
