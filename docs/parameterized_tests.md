# Parameterized tests

[User guide](README.md)

A parameterized test runs one body with each value of a list.
Each value makes a separate test case. It has its own name, and you can select it with the filter.
Use a parameterized test for a data table, for example texture sizes, file formats or edge values.

## A first example

```cpp
#include "sueve/sueve_unit.hpp"

namespace {

class TextureSize : public sueve::TestWithParam<int> {};

TEST_P(TextureSize, IsAPowerOfTwo) {
  const int size = get_param();
  EXPECT_EQ(size & (size - 1), 0) << "size " << size;
}

INSTANTIATE_TEST_SUITE_P(Common, TextureSize, sueve::values(64, 256, 1024));

}  // namespace
```

The run prints this text:

```text
[----------] 3 tests from Common/TextureSize
[ RUN      ] Common/TextureSize.IsAPowerOfTwo/0
[       OK ] Common/TextureSize.IsAPowerOfTwo/0 (0 ms)
[ RUN      ] Common/TextureSize.IsAPowerOfTwo/1
[       OK ] Common/TextureSize.IsAPowerOfTwo/1 (0 ms)
[ RUN      ] Common/TextureSize.IsAPowerOfTwo/2
[       OK ] Common/TextureSize.IsAPowerOfTwo/2 (0 ms)
[----------] 3 tests from Common/TextureSize (0 ms total)
```

Do these steps:

1. Write a fixture that derives from `sueve::TestWithParam<T>`. `T` is the parameter type.
2. Write each test case with `TEST_P(Fixture, Name)`. In the body, `get_param()` gives the value.
3. Give the values with `INSTANTIATE_TEST_SUITE_P(Prefix, Fixture, value list)`.

```mermaid
flowchart LR
  test_p["TEST_P(TextureSize, IsAPowerOfTwo)"] --> cases
  instantiation["INSTANTIATE_TEST_SUITE_P(Common, TextureSize, values(64, 256, 1024))"] --> cases
  subgraph cases ["Suite Common/TextureSize"]
    case0["IsAPowerOfTwo/0: 64"]
    case1["IsAPowerOfTwo/1: 256"]
    case2["IsAPowerOfTwo/2: 1024"]
  end
```

All macros have a long form too: `SUEVE_TEST_P` and `SUEVE_INSTANTIATE_TEST_SUITE_P`.

## Names

Each test case has the full name `Prefix/Fixture.Name/Index`:

- The suite is `Prefix/Fixture`, for example `Common/TextureSize`.
- The name is `Name/Index`, for example `IsAPowerOfTwo/2`.
- The index is the position of the value in the list. The first index is 0.

The filter, `--list-tests`, the console, the agent reporter and the results file use these names.
`*` and `?` in the filter also match `/`:

| Filter | Runs |
| --- | --- |
| `Common/*` | All test cases of the instantiation `Common` |
| `*/TextureSize.IsAPowerOfTwo/*` | `IsAPowerOfTwo` with each value of each instantiation |
| `*.IsAPowerOfTwo/2` | The third value of each instantiation |
| `*-*/0` | All test cases, but not the first value |

Each instantiation is a suite. Its test cases have the order of the `TEST_P` macros in the source file.
The values of each `TEST_P` come one after the other.

## Value lists

The third argument of `INSTANTIATE_TEST_SUITE_P` is a value list:

| Value list | Values |
| --- | --- |
| `sueve::values(a, b, ...)` | The arguments, in their order |
| `sueve::values_in(container)` | The elements of a container, a `std::array` or a C array |
| `sueve::values_in(first, last)` | The elements from `first` to `last` |
| `sueve::range(begin, end)` | `begin`, `begin + 1`, ... while the value is less than `end` |
| `sueve::range(begin, end, step)` | `begin`, `begin + step`, ... while the value is less than `end` |
| `sueve::booleans()` | `false`, then `true` |
| `sueve::combine(list, list, ...)` | Each combination of the values of the lists, as a `std::tuple` |

Each value must convert to the parameter type without a cast. Else the code does not compile.

```cpp
#include <array>
#include <string>
#include <tuple>

#include "sueve/sueve_unit.hpp"

namespace {

constexpr std::array<const char*, 3> FORMATS{"png", "tga", "dds"};

class ImageFormat : public sueve::TestWithParam<std::string> {};

TEST_P(ImageFormat, HasThreeLetters) { EXPECT_EQ(get_param().size(), 3U); }

INSTANTIATE_TEST_SUITE_P(Supported, ImageFormat, sueve::values_in(FORMATS));

class MipLevel : public sueve::TestWithParam<int> {};

TEST_P(MipLevel, IsInTheChain) { EXPECT_LT(get_param(), 12); }

INSTANTIATE_TEST_SUITE_P(EvenLevels, MipLevel, sueve::range(0, 12, 2));

class Filtering
    : public sueve::TestWithParam<std::tuple<int, bool>> {};

TEST_P(Filtering, KeepsTheSize) {
  const auto [size, linear] = get_param();
  EXPECT_GT(size, 0) << (linear ? "linear" : "nearest");
}

INSTANTIATE_TEST_SUITE_P(AllModes, Filtering,
                         sueve::combine(sueve::values(16, 32),
                                        sueve::booleans()));

}  // namespace
```

`combine` changes the last value first, as nested loops do.
In this example, the values of `AllModes` are `(16, false)`, `(16, true)`, `(32, false)` and `(32, true)`.

A step that does not make the value larger gives no values, for example `sueve::range(0, 10, 0)` or `sueve::range(0U, 10U, -1)`.
For an integer type, the values stop before a value that does not fit in the type.

## The fixture

`sueve::TestWithParam<T>` derives from `sueve::Test`. So a parameterized fixture has the same lifecycle as the fixture of `TEST_F`:

- `get_param()` is available in the constructor, in `set_up()`, in the body and in `tear_down()`.
- `set_up_test_suite()` and `tear_down_test_suite()` run one time for each instantiation, because each instantiation is a suite.
- `--repeat`, `--shuffle` and `--fail-fast` work as for other test cases. `--shuffle` keeps the test cases of an instantiation together.

```cpp
#include <cstddef>
#include <vector>

#include "sueve/sueve_unit.hpp"

namespace {

class VertexBuffer : public sueve::TestWithParam<int> {
 protected:
  VertexBuffer() : _vertices(get_param()) {}
  const std::vector<float>& vertices() const { return _vertices; }

 private:
  std::vector<float> _vertices;
};

TEST_P(VertexBuffer, HasTheRequestedSize) {
  EXPECT_EQ(vertices().size(), static_cast<std::size_t>(get_param()));
}

INSTANTIATE_TEST_SUITE_P(Small, VertexBuffer, sueve::values(1, 3, 8));
INSTANTIATE_TEST_SUITE_P(Large, VertexBuffer, sueve::range(1000, 4000, 1000));

}  // namespace
```

You can write the instantiation before or after the `TEST_P` macros, and in another source file of the same executable.
The value list runs before `main()`. It can use the variables above it in the same source file.

## Mistakes

| Mistake | Result |
| --- | --- |
| A fixture with `TEST_P`, but no `INSTANTIATE_TEST_SUITE_P` | Registration error: exit code 2, and no test case runs |
| `INSTANTIATE_TEST_SUITE_P` for a fixture without `TEST_P` | Registration error |
| A value list without values | Registration error |
| A value that does not convert to the parameter type | Compile error |
| `INSTANTIATE_TEST_SUITE_P` or `TEST_P` with a fixture that does not derive from `sueve::TestWithParam<T>` | Compile error |
| `TEST_F` with a fixture that derives from `sueve::TestWithParam<T>` | Compile error |
| An empty prefix | Compile error |
| One prefix two times for one fixture in one source file | Compile error. In two source files: a registration error |

The registration errors have these texts:

```text
The parameterized test suite 'TextureSize' has no INSTANTIATE_TEST_SUITE_P.
The instantiation 'Common/TextureSize' has no TEST_P.
The instantiation 'Common/TextureSize' has no values.
```

## Results

The results file has no other fields for a parameterized test case. `suite` is `Common/TextureSize`, and `name` is `IsAPowerOfTwo/2`.

sueve does not print the value of a test case. To see it in a failure, add it to the message with `<<`, as the first example does.

[Limits](limits.md#parameterized-tests) has the limits of parameterized tests.
