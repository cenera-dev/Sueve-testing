<p align="center">
  <img src="docs/sueve_logo.png" alt="sueve" width="640">
</p>

# sueve

sueve is a C++20 testing library for a game engine. It also works in other C++ projects.

- Its macros and its console output are like those of GoogleTest: `TEST`, `TEST_F`, `TEST_P`, `TYPED_TEST`, `EXPECT_*` and `ASSERT_*`.
- It has benchmarks with a baseline, and property tests that shrink a failed case.
- It writes coloured output in a Windows console, and a JSON results file. HTML reports are not in this version.
- `sueve_discover_tests()` makes one CTest test for each test case.
- It needs only CMake, a C++20 compiler and the C++ standard library.
- It works with exceptions and RTTI turned off. An `ASSERT_*` check uses `return`, not `throw`.

## Example

```cpp
#include "sueve/sueve_unit.hpp"

namespace {

int add_health(int health, int bonus) { return health + bonus; }

}  // namespace

TEST(Health, AddsTheBonus) { EXPECT_EQ(add_health(90, 10), 100); }
```

```console
> engine_tests
[==========] Running 1 test from 1 test suite.
[----------] 1 test from Health
[ RUN      ] Health.AddsTheBonus
[       OK ] Health.AddsTheBonus (0 ms)
[----------] 1 test from Health (0 ms total)

[==========] 1 test from 1 test suite ran. (0 ms total)
[  PASSED  ] 1 test.
```

## Add sueve to your project

Put the sueve sources in your project, for example in `external/sueve`. Then add them with CMake:

```cmake
cmake_minimum_required(VERSION 3.24)
project(engine LANGUAGES CXX)

add_subdirectory(external/sueve)

enable_testing()

add_executable(engine_tests engine_tests.cpp)
target_link_libraries(engine_tests PRIVATE sueve::sueve sueve_main)

sueve_discover_tests(engine_tests)
```

- `sueve_main` gives a `main()` function. To write your own, see [Build and use](docs/build.md#your-own-main).
- `sueve_discover_tests()` lists the test cases after each build. `ctest` then runs each test case in its own process.
- You can also add sueve with `FetchContent`. See [Build and use](docs/build.md).

## Build sueve alone

Use the presets in the top folder of sueve:

```sh
cmake --preset vs2026
cmake --build --preset debug
cmake --build --preset release
```

The presets use Visual Studio 2026. On Linux, use the usual CMake commands. See [Work on sueve](docs/development.md).

## Requirements

- CMake 3.24 or later. The presets need CMake 4.2 or later.
- A C++20 compiler. MSVC of Visual Studio 2026 and GCC 13.3 are tested. See [Supported compilers](docs/configuration.md#supported-compilers).
- No other library.

## Documentation

The [user guide](docs/README.md) has a page for each feature. Start there.
If you know GoogleTest, read [Coming from GoogleTest](docs/coming_from_gtest.md).
Read [Limits](docs/limits.md) before you depend on sueve.

## License

sueve has the MIT license. See [LICENSE](LICENSE).
