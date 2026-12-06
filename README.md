<p align="center">
  <img src="docs/sueve_logo.png" alt="sueve" width="640">
</p>

# sueve

sueve is a C++20 testing library. It was made for a game engine, and it also works in other C++ projects.

- Its macros and its console output are like those of GoogleTest: `TEST`, `TEST_F`, `TEST_P`, `TYPED_TEST`, `EXPECT_*` and `ASSERT_*`.
- It has unit tests, property tests and benchmarks in one library.
- It writes coloured output in a Windows console, and a JSON results file. It makes no HTML reports.
- `sueve_discover_tests()` makes one CTest test for each test case.

## Why sueve exists

### A game engine has special needs

- Many engines turn off exceptions and RTTI. sueve works with both turned off. An `ASSERT_*` check stops the current function with `return`, not `throw`.
- An engine can run on a platform without a usual console or file system. sueve gets its output, its time and its files only from a host. You can give your own host.
- An engine must control its dependencies. sueve needs only CMake, a C++20 compiler and the C++ standard library.

See [Build and use](docs/build.md) and [Reporters and hosts](docs/reporters_and_hosts.md).

### One library, not three

Unit tests, property tests and benchmarks often need three libraries. For example, GoogleTest needs Google Benchmark for benchmarks and another library, such as RapidCheck, for property tests.
sueve has all three, with one runner, one console output and one results file:

- `TEST` and `TEST_F` are unit tests with the GoogleTest macros.
- `PROPERTY` runs its body with many generated arguments. When a case fails, sueve shrinks it to the smallest case that fails.
- `BENCHMARK` measures the time of a loop. sueve can compare it with a baseline from an earlier run.

See [Properties](docs/properties.md) and [Benchmarks](docs/benchmarks.md).

### A run must prove something

A run without a failure can still prove nothing. For example, a filter can match no test case, or a test case can have no check.
With `--strict`, sueve fails such a run and prints the reasons.

- `--reporter=agent` writes short output for a script or an AI agent. Each failure has the flag that runs the test case again.
- `--results=FILE` writes a JSON file in a versioned schema, `sueve-results/1`.
- Different exit codes show a failed test case, an incorrect flag and an executable without test cases.

See [Run the test cases](docs/running.md) and [Results file](docs/results.md).

### An experiment with AI agents

AI coding agents wrote the code, the tests and the documentation of sueve. One maintainer gave the direction and made the decisions.
A gate controlled each change. [How sueve is made](docs/how_sueve_is_made.md) shows the method, the numbers and the limits. Read it before you decide how much to trust sueve.

## How sueve is different

| | sueve | GoogleTest | Catch2 | doctest |
| --- | --- | --- | --- | --- |
| Macros | The GoogleTest macros | `TEST`, `EXPECT_*`, `ASSERT_*` | `TEST_CASE`, `CHECK`, `REQUIRE` | `TEST_CASE`, `CHECK`, `REQUIRE` |
| A failed fatal check with exceptions off | Returns from the current function | Returns from the current function | Calls `std::terminate` | `REQUIRE` is not defined, or it continues as a `CHECK` |
| Property tests that shrink a failed case | Yes | No. Use another library | No | No |
| Benchmarks | Yes, with a baseline | No. Use Google Benchmark | Yes | No |
| Strict mode for runs that prove nothing | Yes | No | Not compared | Not compared |

The facts about the other libraries come from their documentation of 2026-12-06. Check them for your version.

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
