# Configuration

[User guide](README.md)

## CMake options

| Option | Default | Effect |
| --- | --- | --- |
| `SUEVE_BUILD_SHARED` | `OFF` | Build `sueve` as a shared library |
| `SUEVE_EXCEPTIONS` | `ON` | Build sueve with exceptions and RTTI |
| `SUEVE_BUILD_TESTS` | `ON` when sueve is the top project, else `OFF` | Build the tests of sueve |

## Macros that you can define

| Macro | Effect |
| --- | --- |
| `SUEVE_NO_SHORT_MACROS` | sueve defines only macros with the prefix `SUEVE_` |

Define it before you include a sueve header, or for the complete target:

```cpp
#define SUEVE_NO_SHORT_MACROS

#include "sueve/sueve_unit.hpp"

SUEVE_TEST(LongNames, Pass) {
  SUEVE_EXPECT_EQ(1 + 1, 2);
  SUEVE_ASSERT_TRUE(true);
  SUEVE_SUCCEED();
}
```

| Short name | Long name |
| --- | --- |
| `TEST`, `TEST_F` | `SUEVE_TEST`, `SUEVE_TEST_F` |
| `TEST_P`, `INSTANTIATE_TEST_SUITE_P` | `SUEVE_TEST_P`, `SUEVE_INSTANTIATE_TEST_SUITE_P` |
| `TYPED_TEST_SUITE`, `TYPED_TEST` | `SUEVE_TYPED_TEST_SUITE`, `SUEVE_TYPED_TEST` |
| `EXPECT_*`, `ASSERT_*` | `SUEVE_EXPECT_*`, `SUEVE_ASSERT_*` |
| `SUCCEED`, `ADD_FAILURE` | `SUEVE_SUCCEED`, `SUEVE_ADD_FAILURE` |
| `FAIL`, `SKIP` | `SUEVE_FAIL`, `SUEVE_SKIP` |
| `SCOPED_TRACE` | `SUEVE_SCOPED_TRACE` |
| `BENCHMARK` | `SUEVE_BENCHMARK` |
| `PROPERTY`, `ASSUME` | `SUEVE_PROPERTY`, `SUEVE_ASSUME` |

Use it when a different header defines one of the short names.
The Windows header `odbcss.h` is an example: it defines `FAIL` and `SUCCEED`. Google Benchmark defines `BENCHMARK`.

## Macros that sueve sets

CMake gives these macros to your targets when they link `sueve::sueve`. Do not define them yourself.

| Macro | When |
| --- | --- |
| `SUEVE_DLL` | `SUEVE_BUILD_SHARED` is on |
| `_HAS_EXCEPTIONS=0` | `SUEVE_EXCEPTIONS` is off, with MSVC |

All names that start with `SUEVE_` or `sueve_` belong to sueve. Do not use names from `sueve::detail`.

## Supported compilers

| Compiler | State |
| --- | --- |
| MSVC 19.5x (Visual Studio 2026), Windows x64 | Tested |
| GCC 13.3, Linux x64 | Tested |
| clang-cl of Visual Studio 2026 (toolset `ClangCL`), Windows x64 | Tested |
| Clang of the Android NDK 27 and 29, `arm64-v8a` and `armeabi-v7a` | Compiles and links, not tested on a device. See [Limits](limits.md#other-platforms) |
| Other versions of Clang and clang-cl | Not tested |
| Other versions of MSVC and GCC | Not tested |
| Other 32-bit platforms | Not tested |
| Other ARM64 platforms | Not tested |
| Apple Clang of Xcode 26, macOS 26 arm64 | Built in CI. The tests run, but they are optional. See [Limits](limits.md#other-platforms) |

- sueve needs CMake 3.24 or later. The presets of sueve need CMake 4.2 or later.
- The tests ran with CMake 3.28 and 4.3. Other versions are not tested.
- sueve compiles after `<windows.h>`, with and without `WIN32_LEAN_AND_MEAN`.
- sueve does not need special compiler flags in your project. It needs C++20, and CMake sets that for you.
