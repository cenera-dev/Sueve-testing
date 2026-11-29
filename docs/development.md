# Work on sueve

[User guide](README.md)

This page is for a person who builds sueve alone and runs its own tests.

## Build on Windows

You need Visual Studio 2026 and CMake 4.2 or later. Run these commands in the top folder of sueve:

```sh
cmake --preset vs2026
cmake --build --preset debug
cmake --build --preset release
```

For the other variants, use one build folder for each variant:

```sh
cmake -S . -B build/vs2026-shared -G "Visual Studio 18 2026" -A x64 -DSUEVE_BUILD_SHARED=ON
cmake -S . -B build/vs2026-noexc -G "Visual Studio 18 2026" -A x64 -DSUEVE_EXCEPTIONS=OFF
```

## Build on Linux

```sh
cmake -S . -B build/gcc -DCMAKE_BUILD_TYPE=Debug
cmake --build build/gcc --parallel
```

## Test executables

The executables are in the folder `bin` of the build folder. Visual Studio adds a folder for each configuration.

| Executable | Contents |
| --- | --- |
| `sueve_tests` | All tests. It uses the object files of sueve, so it reaches private code |
| `sueve_public_tests` | The tests that use only public headers. It links the real library |
| `sueve_smoke` | Test cases that pass, fail and skip. A script compares the output |
| `sueve_process_*` | Small programs. A script checks their exit codes and their output. `sueve_process_failing_objects` uses the object files |

## Check scripts

Each script builds sueve first, except the name check. A script that finds a problem prints it and returns an error.

```sh
cmake -DBUILD_DIR=build/vs2026 -DCONFIG=Debug -P tools/sueve_check_smoke.cmake
cmake -DBUILD_DIR=build/vs2026 -DCONFIG=Debug -P tools/sueve_check_process.cmake
cmake -DBUILD_DIR=build/vs2026 -DCONFIG=Debug -P tools/sueve_check_compile.cmake
cmake -DBUILD_DIR=build/vs2026 -DCONFIG=Debug -P tools/sueve_check_test_count.cmake
cmake -P tools/sueve_check_names.cmake
```

| Script | What it checks |
| --- | --- |
| `sueve_check_smoke.cmake` | The console output, except line ends, folders and durations |
| `sueve_check_process.cmake` | Exit codes, flags and environment variables |
| `sueve_check_compile.cmake` | Code that must not compile or link |
| `sueve_check_test_count.cmake` | Each test case of the two test executables runs and passes. CMake lists each source file |
| `sueve_check_names.cmake` | File names and header guards |

```mermaid
flowchart LR
  src["src/ and include/"] --> objects["Object libraries"]
  objects --> lib["sueve"]
  objects --> process_objects["sueve_process_failing_objects"]
  objects --> tests["sueve_tests"]
  lib --> public["sueve_public_tests"]
  lib --> smoke["sueve_smoke"]
  lib --> process["Other sueve_process_*"]
  tests --> count["Test count script"]
  public --> count
  smoke --> smoke_script["Smoke script"]
  process --> process_script["Process script"]
  process_objects --> process_script
```

## Check the console by hand

The scripts cannot see a real console. Run the smoke executable in a console and look at the colours:

```sh
build/vs2026/bin/Debug/sueve_smoke
```

Passing tags are green, failing tags are red, and skip tags are yellow.
Five test cases fail on purpose, and one test case is skipped.

Also check the code page. Run `chcp` before and after the executable. The two numbers must be equal.
