# Typed tests

[User guide](README.md)

A typed test runs one body with each type of a list.
Each type makes a separate test case. It has its own name, and you can select it with the filter.
Use a typed test for generic code, for example a vector of `float` and of `double`, or a container with two allocators.

## A first example

```cpp
#include <vector>

#include "sueve/sueve_unit.hpp"

namespace {

template <typename T>
class VectorMath : public sueve::Test {
 protected:
  T sum(const std::vector<T>& values) const {
    T total{};
    for (const T value : values) {
      total += value;
    }
    return total;
  }
};

using Scalars = sueve::Types<float, double>;
TYPED_TEST_SUITE(VectorMath, Scalars);

TYPED_TEST(VectorMath, AddsTheValues) {
  const std::vector<TypeParam> values{TypeParam{1}, TypeParam{2}};
  EXPECT_EQ(this->sum(values), TypeParam{3});
}

}  // namespace
```

The run prints this text:

```text
[----------] 1 test from VectorMath/0
[ RUN      ] VectorMath/0.AddsTheValues
[       OK ] VectorMath/0.AddsTheValues (0 ms)
[----------] 1 test from VectorMath/0 (0 ms total)

[----------] 1 test from VectorMath/1
[ RUN      ] VectorMath/1.AddsTheValues
[       OK ] VectorMath/1.AddsTheValues (0 ms)
[----------] 1 test from VectorMath/1 (0 ms total)
```

Do these steps:

1. Write a fixture template with one type parameter. It derives from `sueve::Test`.
2. Give the types with `TYPED_TEST_SUITE(Fixture, sueve::Types<...>)`. Write it before the `TYPED_TEST` macros.
3. Write each test case with `TYPED_TEST(Fixture, Name)`.

```mermaid
flowchart LR
  suite["TYPED_TEST_SUITE(VectorMath, Types&lt;float, double&gt;)"] --> cases
  test["TYPED_TEST(VectorMath, AddsTheValues)"] --> cases
  subgraph cases ["Test cases"]
    case0["VectorMath/0.AddsTheValues: float"]
    case1["VectorMath/1.AddsTheValues: double"]
  end
```

All macros have a long form too: `SUEVE_TYPED_TEST_SUITE` and `SUEVE_TYPED_TEST`.

## In the body

| Name | Meaning |
| --- | --- |
| `TypeParam` | The type of this test case, for example `float` |
| `TestFixture` | The fixture for this type, for example `VectorMath<float>` |
| `this->` | Gives the members of the fixture |

The fixture is a base class that depends on `TypeParam`. So C++ does not find its members without `this->` or `TestFixture::`.

```cpp
#include <cstddef>
#include <memory>
#include <vector>

#include "sueve/sueve_unit.hpp"

namespace {

template <typename Allocator>
class VertexStore : public sueve::Test {
 public:
  static constexpr std::size_t CAPACITY = 64;

 protected:
  void set_up() override { _vertices.reserve(CAPACITY); }
  std::vector<float, Allocator>& vertices() { return _vertices; }

 private:
  std::vector<float, Allocator> _vertices;
};

TYPED_TEST_SUITE(VertexStore, sueve::Types<std::allocator<float>>);

TYPED_TEST(VertexStore, KeepsTheCapacity) {
  this->vertices().push_back(1.0F);
  EXPECT_GE(this->vertices().capacity(), TestFixture::CAPACITY);
}

}  // namespace
```

## Names

Each test case has the full name `Fixture/Index.Name`:

- The suite is `Fixture/Index`, for example `VectorMath/1`.
- The index is the position of the type in the list. The first index is 0.
- The name is the second argument of `TYPED_TEST`.

The filter, `--list-tests`, the console, the agent reporter and the results file use these names.
`*` and `?` in the filter also match `/`:

| Filter | Runs |
| --- | --- |
| `VectorMath/*` | All test cases of `VectorMath` with each type |
| `VectorMath/1.*` | All test cases of `VectorMath` with the second type |
| `*.AddsTheValues` | `AddsTheValues` with each type |

Each type is a suite. Its test cases have the order of the `TYPED_TEST` macros in the source file.

## The fixture

Each type has its own fixture class, for example `VectorMath<float>`. So:

- The fixture has the same lifecycle as the fixture of `TEST_F`: constructor, `set_up()`, body, `tear_down()`, destructor.
- `set_up_test_suite()` and `tear_down_test_suite()` run one time for each type, because each type is a suite.
- `--repeat`, `--shuffle` and `--fail-fast` work as for other test cases. `--shuffle` keeps the test cases of a type together.

## Mistakes

| Mistake | Result |
| --- | --- |
| A `TYPED_TEST` without `TYPED_TEST_SUITE` before it | Compile error: the name `Fixture_SueveTypes` is not declared |
| `TYPED_TEST_SUITE` with `sueve::Types<>` | Compile error |
| `TYPED_TEST_SUITE` with a type that is not `sueve::Types<...>`, for example `int` | Compile error |
| A fixture template that does not derive from `sueve::Test` | Compile error |
| A fixture that is not a template | Compile error |
| Two `TYPED_TEST_SUITE` macros for one fixture | Compile error |

## Results

The results file has no other fields for a typed test case. `suite` is `VectorMath/1`, and `name` is `AddsTheValues`.

sueve does not print the type of a test case. To see it in a failure, add a text to the message with `<<`.

[Limits](limits.md#typed-tests) has the limits of typed tests.
