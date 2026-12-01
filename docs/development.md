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

## Gate

The gate is one command for all checks of a change. Run it in the top folder of your worktree.

The full mode runs each check. Use it for the rebased branch, before the merge:

```sh
cmake -DBUILD_DIR=build/vs2026 -DCONFIG=Debug -P tools/sueve_gate.cmake
```

The fast mode runs fewer checks. Use it before each commit:

```sh
cmake -DBUILD_DIR=build/vs2026 -DCONFIG=Debug -DMODE=fast -P tools/sueve_gate.cmake
```

The fast mode does not run these checks:

- The `clang-analyzer-*` checks of clang-tidy.
- `compile`.
- `pierzu`.

A fast pass ends with `sueve gate: PASSED (fast)`. Only `sueve gate: PASSED` is a pass of all checks.
A different value of `MODE` is a failure.

The full mode does these checks in this order. It stops at the first check that fails.

```mermaid
flowchart LR
  tree["arguments, tree, main"] --> build["build"]
  build --> names["names, clang-format"]
  names --> tidy["clang-tidy"]
  names --> scripts["test_count, smoke, process, compile"]
  tidy --> pierzu["pierzu"]
  scripts --> pierzu
  pierzu --> last["tree"]
```

| Check | What it checks |
| --- | --- |
| `arguments` | The build folder, the configuration, the mode and the current folder. No other gate runs in this worktree |
| `tree` | The branch `main` exists. The files, `HEAD` and the base are the same at the start and at the end |
| `main` | The gate makes a copy of the base to compare with |
| `build` | A fresh configuration and a clean build, with no warning |
| `names` | File names and header guards |
| `clang-format` | The format of each C++ file that differs from the base, without `clang-format off` |
| `clang-tidy` | No warning in these files. A header needs a `.cpp` file that includes it. This check runs beside the next four checks |
| `test_count`, `smoke`, `process`, `compile` | The check scripts below |
| `pierzu` | A score of 90 or more, and no warning that the base does not have |

The base is the newest commit of `main` that your branch has. Rebase before you merge, and run the gate again.

The gate finds the tools. A tool that it cannot find is a failure.
The last line is `sueve gate: PASSED`, `sueve gate: PASSED (fast)` or `sueve gate: FAILED (<check>)`.
The exit code is 0 only when all checks of the mode passed.
After a failure, the gate prints 40 lines of the check or fewer.
After a pass, one line gives the number of files or checks of each check.
A note in this line is a limit of the result. Tell it to the reviewer:

- Pierzu cannot read all code of a changed file, so it did not measure that code.
  One old finding of a file can hide new code of the same file.
- clang-tidy does not see the code that belongs to an option of `cl`.
- clang-tidy found warnings in files that did not change. They are not a failure, but a changed file can be their cause.
- Some files are not committed. The gate checks the files on disk, and a merge takes the commits.

Other limits of the gate:

- When a changed header is inactive in its source, clang-tidy tries 8 other sources. If no source reads it, the check fails.
- clang shows 6 levels of a macro. A warning with more levels is a failure also in an unchanged file.
- A changed function that throws can cause a warning in an unchanged `noexcept` function. It is only a note.
- A changed macro can cause a warning at its argument in an unchanged file. It is only a note, at each macro depth.
- A new check in `.clang-tidy` can find more warnings in the test files of the gate. Then `clang-tidy` fails.
- clang-tidy checks a changed header through one source. It does not check the macros and templates that this source does not use.
- The complete `clang-tidy` check has a limit of 30 minutes. A change of many test files can need more in the full mode.
- Pierzu does not measure the files in `test/`. A complex test function gives no warning and does not change the score.
- A Pierzu warning of the base that gets a worse value is not new. Only the score can stop it.
- When the base has a Pierzu warning, a test of the same file can hide a new one.
- When the base has a Pierzu clone warning, each change can fail.
- git does not show ignored files and files that are marked as unchanged. The gate checks them, but the note does not count them.
- The option `OneLineFormatOffRegex` in `.clang-format` can hide lines from the format check.
- clang-tidy checks a source with the compile definitions of one of its targets.
- A change of `.clang-format` or `.clang-tidy` does not check the files that did not change.

The gate needs Windows, `git` and `pierzu`. It also needs Visual Studio 2026 with its Clang tools.
You can also pass `-DCONFIG=Release`. The other variants are not part of the gate.

Do not change a file while the gate runs. The check `tree` finds the change and fails.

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
