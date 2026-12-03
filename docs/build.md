# Build and use

[User guide](README.md)

## What you need

- CMake 3.24 or later.
- A C++20 compiler. See [Supported compilers](configuration.md#supported-compilers).

## Targets

```mermaid
flowchart LR
  tests["Your test executable"] --> sueve["sueve::sueve<br>library and headers"]
  tests --> main["sueve_main<br>main() function"]
  main --> sueve
  tests --> engine["Your code"]
```

| Target | Type | Contents |
| --- | --- | --- |
| `sueve::sueve` | Static library, or shared library with `SUEVE_BUILD_SHARED` | All of sueve, and the include folder |
| `sueve_main` | Always a static library | A `main()` function |

Link both targets. `sueve_main` alone does not give the include folder to your target.

## Add sueve with add_subdirectory

Put the sueve sources in your project, for example in `external/sueve`. Then add them:

```cmake
cmake_minimum_required(VERSION 3.24)
project(engine LANGUAGES CXX)

add_subdirectory(external/sueve)

add_executable(engine_tests first_test.cpp)
target_link_libraries(engine_tests PRIVATE sueve::sueve sueve_main)
```

## Add sueve with FetchContent

Give the full hash of one commit. A branch name can give you different sources each time.
Replace `<commit>` with the hash:

```cmake
cmake_minimum_required(VERSION 3.24)
project(engine LANGUAGES CXX)

include(FetchContent)
FetchContent_Declare(sueve
    GIT_REPOSITORY https://github.com/xurdegarpal/Sueve-testing.git
    GIT_TAG        <commit>)
FetchContent_MakeAvailable(sueve)

add_executable(engine_tests first_test.cpp)
target_link_libraries(engine_tests PRIVATE sueve::sueve sueve_main)
```

sueve has no install rules, so `find_package()` cannot find it.

Both forms also give the CMake function `sueve_discover_tests()`. It makes one CTest test for each test case.
See [One CTest test for each test case](running.md#one-ctest-test-for-each-test-case).

## The first test executable

Write `first_test.cpp`:

```cpp
#include "sueve/sueve_unit.hpp"

TEST(FirstSuite, Passes) { EXPECT_EQ(1 + 1, 2); }
```

Build and run it:

```console
> engine_tests
[==========] Running 1 test from 1 test suite.
[----------] 1 test from FirstSuite
[ RUN      ] FirstSuite.Passes
[       OK ] FirstSuite.Passes (0 ms)
[----------] 1 test from FirstSuite (0 ms total)

[==========] 1 test from 1 test suite ran. (0 ms total)
[  PASSED  ] 1 test.
```

Compile each test source directly into the test executable.
The linker removes unused objects of a static library, and their test cases with them.
See [Limits](limits.md#executables-and-libraries).

| Header | Contents |
| --- | --- |
| `sueve/sueve_unit.hpp` | `TEST`, `TEST_F`, `TEST_P`, `TYPED_TEST`, `SCOPED_TRACE` and all checks |
| `sueve/sueve_bench.hpp` | `BENCHMARK`, `do_not_optimize()`, `TEST` and all checks. See [Benchmarks](benchmarks.md) |
| `sueve/sueve_property.hpp` | `PROPERTY`, `ASSUME`, `Source`, the generators and all checks. See [Properties](properties.md) |
| `sueve/sueve_core_entry.hpp` | `init()` and `run_all()` |
| `sueve/sueve.hpp` | All of sueve |

## Your own main()

Do not link `sueve_main` when you write your own `main()`.
Call `init()`, use the arguments that stay, then call `run_all()`:

```cpp
#include <iostream>

#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_unit.hpp"

TEST(OwnMain, Passes) { SUCCEED(); }

int main(int argc, char** argv) {
  sueve::init(argc, argv);
  for (int index = 1; index < argc; ++index) {
    std::cout << "own argument: " << argv[index] << '\n';
  }
  return sueve::run_all();
}
```

`init()` removes the flags of sueve from `argv` and updates `argc`:

```console
> engine_tests --scene=small --filter=OwnMain.*
own argument: --scene=small
Note: filter = OwnMain.*
[==========] Running 1 test from 1 test suite.
[----------] 1 test from OwnMain
[ RUN      ] OwnMain.Passes
[       OK ] OwnMain.Passes (0 ms)
[----------] 1 test from OwnMain (0 ms total)

[==========] 1 test from 1 test suite ran. (0 ms total)
[  PASSED  ] 1 test.
```

| Call | Argument that is not a sueve flag |
| --- | --- |
| `init(argc, argv)` | It stays in `argv` |
| `init(argc, argv, sueve::ExtraArgs::REJECT)` | It is a usage error. `sueve_main` uses this form |

`init()` returns a status. `run_all()` without arguments uses the same status, so you can ignore it:

| Status | What `init()` printed | What `run_all()` does |
| --- | --- | --- |
| `InitStatus::READY` | Nothing | It runs the test cases |
| `InitStatus::HELP_SHOWN` | The usage | It returns 0 and runs nothing |
| `InitStatus::USAGE_ERROR` | The error and the usage | It returns 2 and runs nothing |

## Static or shared library

The default is a static library. To get a shared library, set the option before you add sueve:

```cmake
cmake_minimum_required(VERSION 3.24)
project(engine LANGUAGES CXX)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(SUEVE_BUILD_SHARED ON CACHE BOOL "" FORCE)
add_subdirectory(external/sueve)

add_executable(engine_tests first_test.cpp)
target_link_libraries(engine_tests PRIVATE sueve::sueve sueve_main)
```

On Windows, the test executable must find `sueve.dll`.
`CMAKE_RUNTIME_OUTPUT_DIRECTORY` puts the DLL and the executable in one folder.
Without it, CMake puts the DLL in the build folder of sueve, and Windows does not find it.

Use the same compiler version and the same runtime library for `sueve.dll` and your executable.
For example, do not use a Debug DLL with a Release executable.

The option does not change `BUILD_SHARED_LIBS` or your other libraries.

## Exceptions and RTTI off

sueve builds with exceptions and RTTI by default. If your project turns them off, set `SUEVE_EXCEPTIONS`:

```cmake
cmake_minimum_required(VERSION 3.24)
project(engine LANGUAGES CXX)

if(MSVC)
    string(REGEX REPLACE "/(EHsc|GR)" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
    add_compile_options(/EHs-c- /GR-)
else()
    add_compile_options(-fno-exceptions -fno-rtti)
endif()

set(SUEVE_EXCEPTIONS OFF CACHE BOOL "" FORCE)
add_subdirectory(external/sueve)

add_executable(engine_tests first_test.cpp)
target_link_libraries(engine_tests PRIVATE sueve::sueve sueve_main)
```

- The option changes only the targets of sueve. You must turn off exceptions in your own targets.
- With MSVC, sueve also gives `_HAS_EXCEPTIONS=0` to each target that links it.
- sueve removes inherited exception and RTTI flags from its own targets. Only the option decides.

With the option on, sueve catches exceptions of test code and reports a fatal failure.
See [Exceptions in test code](test_cases.md#exceptions-in-test-code).
