# CLAUDE.md — sueve

sueve is a C++20 testing library for a game engine. It has a GTest-like API, benchmarks, coloured console output and a JSON results file.

## 1. Start here

1. Read `spec/sueve_spec.md` (foundations) and `spec/sueve_phase1_spec.md` (current phase) before you do any work. The specs are the source of truth.
   `spec/` and `reports/` are git-ignored, so they exist only in the main checkout (the worktree that has `main`). From a worktree, find its path with `git worktree list`.
2. Read `spec/progress.md`. It shows the current step, the claimed steps and the held reviews.
3. Do not commit `spec/` or `reports/`. Both are in `.gitignore`.
4. Do not copy spec text into the repository, `docs/` or commit messages.
5. If the spec does not cover a decision, stop. Treat the change as **Human review**.

## 2. Hard rules

- Use C++20, CMake and the C++ standard library only. Add no third-party dependency.
- Keep the library host-agnostic. Put OS headers only in `src/host/<platform>/` and in the test files that the spec permits. The host module holds the host interfaces and one implementation per platform; CMake selects the platform sources. Do not add a platform `#if` in other code.
- Use header guards. Do not use `#pragma once`.
- Keep macros thin. Put the logic in ordinary functions.
- Make the library work with exceptions and RTTI turned off. `ASSERT_*` stops a test with `return`. Do not use `throw`, `dynamic_cast` or `typeid` in the library.
- Run test cases on one thread (phase 1).
- Treat a comment as a failure to express intent in code (Clean Code). Use names, small functions and types first. Write a comment only when the code cannot show the intent: a non-obvious reason, a warning of consequences, or a tool directive (`NOLINT`). Do not restate code, keep commented-out code or write change logs. Closing comments for namespaces and header guards stay (tooling requires them).
- Do not weaken a check (`NOLINT`, disabled warning, removed or skipped test) without Human review.

## 3. Repository layout

```
include/sueve/          public API headers (flat)
src/include/<module>/   private headers
src/<module>/           sources (.cpp)
src/host/<platform>/    host implementations (OS headers; see section 2)
test/<module>/          self-tests (also test/compile/, test/process/ and test/bootstrap/)
docs/                   public documentation (STE)
tools/                  helper tools and scripts
spec/                   private spec       (git-ignored)
reports/                human review files (git-ignored)
```

Modules: `core`, `unit`, `host`, `main`, `bench`, `property`, `chaos`, `report`. `fuzz` and `image` are deferred.

## 4. Naming and files

| Item | Style | Example |
| --- | --- | --- |
| Classes, structs, enums, type aliases, template parameters | CamelCase | `TestCase`, `Kind` |
| Functions, methods, variables, parameters, concepts | snake_case | `run_all()`, `arbitrary<T>` |
| Private and protected members | `_` + snake_case | `_registry` |
| Static data members (not constant) | `_` + snake_case | `_instance_count` |
| Enumerators, constants | UPPER_CASE | `Kind::UNIT`, `MAX_ITERATIONS` |
| Macros | UPPER_CASE, `SUEVE_` prefix | `SUEVE_TEST` |
| Library files | `sueve_<folder>_<name>.hpp/.cpp` | `sueve_core_discovery.hpp` |
| Test files | `test_<module>_<name>.hpp/.cpp` | `test_core_discovery.cpp` |

A class exposes no data members: give access through member functions. A struct holds only public data, for example `TestCase` and `RunConfig`. clang-tidy checks this in part. Code review checks the rest.

Declare every enum as `enum class` with an explicit base type. Use `std::uint8_t` unless the values need a larger type. Example: `enum class Kind : std::uint8_t { UNIT, PROPERTY };`.

Header guard = file name in upper case, dot replaced by underscore:

```cpp
#ifndef SUEVE_CORE_DISCOVERY_HPP
#define SUEVE_CORE_DISCOVERY_HPP

// ...

#endif  // SUEVE_CORE_DISCOVERY_HPP
```

Formatting: `.clang-format` (Google style). Static analysis: `.clang-tidy`. "clang-tidy clean" means zero warnings in changed files.

Check names and guards: `cmake -P tools/sueve_check_names.cmake`.
Run all checks: `cmake -DBUILD_DIR=build/vs2026 -DCONFIG=Debug -P tools/sueve_gate.cmake` (the gate, see `docs/development.md`).
The fast gate has `-DMODE=fast` before `-P`. Section 6 says when. Only `sueve gate: PASSED` is a pass of all checks.

## 5. Build

The build uses Visual Studio 2026 (MSVC) through the CMake Visual Studio generator.

Requirements: CMake 3.24 or later (CMake 4.2 or later for the presets), Visual Studio 2026 18.0 or later, `/std:c++20`. The gate also needs git 2.31 or later, the Clang tools of Visual Studio 2026 (clang-format and clang-tidy 22), Pierzu, and Python 3.11 or later as `python` for the Claude guard. `asturtool check` checks them all (`asturtool.toml`). Build output goes to `build/<preset>/`. Project version: `0.1.0`.

```
cmake --preset vs2026            # configure (Visual Studio 18 2026, x64)
cmake --build --preset debug     # build Debug
cmake --build --preset release   # build Release
```

- Use the presets in `CMakePresets.json`. Do not pass generator or compiler flags by hand. The variants of a milestone are an exception: see `docs/development.md`.
- List every source file and header file by name in the `CMakeLists.txt` of its module. Do not use `file(GLOB)`.
- Find tool locations on this machine yourself (for example `where`, or `vswhere` for Visual Studio and its Clang tools). Do not write machine-specific paths into committed files.
- `.claude/settings.json` lists the commands that run without a prompt. The allow list applies to the Bash tool only. Its deny rules catch common forms of `git push` and `cmake -E`. They do not stop every form.
- The `clang-tidy` preset uses Ninja + clang-cl only to make `compile_commands.json` for clang-tidy. Do not use it to build.
- Sometimes build with the `ClangCL` toolset to find portability problems.

## 6. Workflow for each change

1. Implement one small change with one purpose.
2. Classify the change: **Low**, **Medium**, **High** or **Human review**.
3. Before each commit that changes code, tests, tools or CMake, run the fast gate: `cmake -DBUILD_DIR=build/vs2026 -DCONFIG=Debug -DMODE=fast -P tools/sueve_gate.cmake`.
   For a commit that changes only documentation, run the name check and `pierzu check . --changed-since main`. Pierzu's exit code 3 means a change for a person (a new `pierzu-ignore`, a switched-off lint, a skipped or removed test, a changed `pierzu.toml`): treat it as Human review. Do not add `pierzu-ignore` comments.
4. Commit on your `work/` branch. Use one line: `[TAG] Description`, for example `[CORE] Add test registry`.
   Tags: `[CORE]`, `[UNIT]`, `[HOST]`, `[MAIN]`, `[BENCH]`, `[PROPERTY]`, `[CHAOS]`, `[REPORT]`, `[BUILD]`, `[TOOLS]`, `[DOCS]`, `[TEST]`. For a change across modules, use the main module's tag or split the change.
5. Do the review steps for the level (table below). Commit each fix as steps 3 and 4 say.
6. When nothing changes any more: run the full gate (no `MODE`) and one build with `SUEVE_EXCEPTIONS=OFF` on the rebased tip. Then bring the step to `main` as section 8 says.
7. Delete the temporary files and folders that you made for the change: probe sources, sample trees, extra build folders, scratch scripts. Do this when you no longer need them, at the latest before you report the change. Do not delete the folders that a held review branch still needs.

`/code-review` and `/simplify` are the default Claude Code skills.

Tell the user the level and the reason, for example: "High: modifies `sueve_core_registry.hpp` (public API)".

| Level | When | Review | Simplify | Result |
| --- | --- | --- | --- | --- |
| Low | No behaviour change: format, comments, docs, private renames in one file, tests for existing behaviour | `/code-review low` | No | Commit |
| Medium | Behaviour change in the private code of one module, no public header changed | `/code-review medium` | `/simplify` | Commit |
| High | Public API additions, cross-module changes, registry, runner, assertions, events, macros, static initialization, DLL boundary, CMake targets | `/code-review high` | `/simplify` | Commit |
| Human review | Breaking API, `results.json` schema, anything outside the spec, new dependency, OS header outside `src/host/`, tooling or convention changes, weakened checks, low confidence | `/code-review high` | `/simplify` | Hold on a separate branch |

Level rules:

1. The highest level that matches applies.
2. If you are not sure, go one level up. Never go down.
3. Split a refactor and a behaviour change into two commits.
4. Platform code is not Human review by itself. A host implementation in `src/host/<platform>/` and its CMake platform selection (`if(WIN32)`) get their level from the normal criteria.

## 7. Human review

1. Use the branch `review/<module>-<topic>` (for example `review/core-registry-api`) in your worktree, not `work/`. Develop the change there. Do not merge it.
2. Run `/simplify`, remove code smells and run `/code-review high`.
3. Write the report `reports/<yyyy-mm-dd>_<module>_<topic>.html` in the main checkout. Add it to Held reviews in `spec/progress.md`. Make it self-contained (inline CSS and SVG, no external scripts):
   - For a question: what must be decided, the options and their effects.
   - For a review: the intent, a diagram when the structure changes, the code or diff, and the code review result.
4. Tell the user that a review is waiting. The user answers in this terminal session.
5. Apply the decision. Then delete the report file and remove it from Held reviews.

While a change waits, continue with independent steps. Stop work that depends on the held change.

## 8. Agents and worktrees

Several agents can work at the same time. Each agent uses its own git worktree.

1. Claim a step in `spec/progress.md` in the main checkout. Claim only a step whose dependencies are on `main`. Do not take a step that another agent claimed.
2. Create your worktree from the main checkout:
   `git worktree add ../Sueve-testing-<module>-<topic> -b work/<module>-<topic> main`
3. Work, build and commit in your worktree. Keep build output in the worktree.
4. When the step is ready: run `git pull --ff-only` in the main checkout, rebase onto `main` and run the checks of section 6 step 6 (the full gate with Pierzu).
5. Ask the user to push the branch. Give the exact command: `git push -u origin <branch>`.
6. After the push, open a pull request with `gh pr create --base main`, or the user opens it. Title: the commit line. Body: the fields of `.github/pull_request_template.md` (level, gate line, faults, review result). See `docs/development.md`.
7. The user merges on GitHub after CI passes. Never merge a pull request. If `main` moved, go to step 4 again.
8. If a rebase conflict is outside your step, stop. Write a Human review question.
9. After the merge: run `git pull --ff-only` in the main checkout and update `spec/progress.md`. Then remove the worktree and delete the branch.

Never run `git push`. The human pushes.

## 9. Documentation and reports

- Write all `docs/` and `reports/` content in Simplified Technical English (ASD-STE100).
- Use short sentences: 20 words maximum for instructions, 25 for descriptions. Use active voice.
- Use one term for one thing.
- Show each concept with a code example that compiles.
- Show flows, architecture and dependencies with a diagram.

## 10. Tests

sueve tests itself with `sueve_tests`, `sueve_public_tests` and the check scripts in `tools/`.
`spec/progress.md` gives the current phase. Work outside that phase is Human review.

- Run the gate as section 6 says: the fast gate before a commit, the full gate before the merge of a step.
- Every behaviour change includes tests in the same commit. Show that each new test can fail: plant one fault. The only exceptions are gaps that the user accepted in the spec.
- Use `static_assert` and concepts for compile-time checks.
- Put a case in `test/compile/` for a compile or link error. Put a case in `test/process/` for behaviour that only a separate process shows. A change of the console layout also updates `test/bootstrap/expected_smoke_output.txt`.
- Write each limit in `docs/limits.md`.
- When a milestone is complete, run all variants: static and shared, Debug and Release, exceptions on and off, with MSVC and GCC.
- When a change touches the console output or the Windows host, ask the user to check the colours and the code page (`docs/development.md`).
