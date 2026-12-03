# How sueve is made

[User guide](README.md)

AI coding agents (Claude Code) wrote the code, the tests and the documentation of sueve.
One person, the maintainer, gave the direction and made the decisions.
A gate controlled each change.

This page shows the method, the numbers and the limits. Read it before you decide how much to trust sueve.

The numbers are for commit `f162875` of 2026-12-03.

## Who does what

| Part | Maintainer | Agents |
| --- | --- | --- |
| Goals and scope | Decides | Propose |
| Specifications | Accepts each one | Write them |
| Code, tests and documentation | Reads some of it | Write all of it |
| Review of each change | Reads the protected changes | Do a code review and a simplify step |
| Changes that weaken a check | Accepts each one by hand | Cannot merge them |
| Merge to `main` | Accepts the protected changes | Merge the other changes after the gate passes |

The specifications are not in this repository.

## The method

```mermaid
flowchart LR
  spec["Specification"] --> change["One small change"]
  change --> fault["Planted fault:<br>the new test must fail"]
  fault --> review["Code review<br>and simplify"]
  review --> fast["Fast gate<br>at each commit"]
  fast --> full["Full gate<br>before the merge"]
  full --> protected{"Protected<br>change?"}
  protected -- no --> main["main"]
  protected -- yes --> user["The maintainer<br>accepts"]
  user --> main
```

1. Each agent works on one step of a specification, in its own git worktree.
2. Each change has one purpose and is one commit.
3. Each change of behaviour has tests in the same commit.
4. The agent plants a fault in the code and shows that the new test fails. Then it removes the fault.
5. A second agent session reviews the change.
6. A git hook runs the fast gate at each commit.
7. A git hook lets `main` move only to a commit that passed the full gate.

[Work on sueve](development.md#gate) describes the gate and the hooks completely.

## What the gate stops

An agent can get a result without a failure in incorrect ways. The gate has a check for each of these ways:

| Incorrect way | Check that finds it |
| --- | --- |
| A test case without a check | The strict gate: `no_checks` |
| A test case with only `SUCCEED()` | The strict gate: `only_succeed` |
| A skipped test case | The strict gate: `skip_not_allowed` |
| A filter that selects nothing | The strict gate: `no_match` |
| A removed test case, or a test case with fewer checks | The inventory. The maintainer must accept the change |
| A new `NOLINT`, a disabled warning or a new `SKIP(` | The hook of `main`. The maintainer must accept the change |
| A change of the gate, the hooks, `.clang-tidy` or the CMake functions | The hook of `main`. The maintainer must accept the change |
| A command that switches off the hooks | The guard of Claude Code |
| A warning of the compiler or of clang-tidy | The gate: the build and `clang-tidy` have no warning |
| Code that is more complex than before | The gate: Pierzu compares the change with the base |

The strict gate is a part of the library, so your project can use it too. These test cases pass without it:

```cpp
#include "sueve/sueve_unit.hpp"

TEST(Strict, HasACheck) { EXPECT_EQ(1, 1); }

TEST(Strict, HasNoCheck) {}

TEST(Strict, HasOnlySucceed) { SUCCEED(); }
```

With `--strict`, the run fails:

```console
> engine_tests --reporter=agent --strict --filter=Strict.*
gate: no_checks: Strict.HasNoCheck
gate: only_succeed: Strict.HasOnlySucceed
sueve: 3 passed, 0 failed, 0 skipped, exit 1, gate FAILED (no_checks 1, only_succeed 1)
```

See [Strict mode](running.md#strict-mode) and [Agent reporter](running.md#agent-reporter).

## Numbers

### Work

| Item | Value |
| --- | --- |
| First commit | 2026-11-28 |
| Days of work | 6 |
| Commits on `main` | 529 |
| Commits for each day | 19 to 131 |
| Commits between 00:00 and 06:00 | 87 |
| Agents at the same time | 3 at most |
| Reverted commits | 0 |

| Tag of the commit | Commits |
| --- | --- |
| `[CORE]` | 126 |
| `[TEST]` | 91 |
| `[TOOLS]` | 87 |
| `[DOCS]` | 73 |
| `[UNIT]` | 41 |
| `[PROPERTY]` | 34 |
| `[BUILD]` | 26 |
| `[REPORT]` | 22 |
| `[BENCH]` | 17 |
| `[HOST]` | 10 |
| `[MAIN]` | 1 |

### Size

| Part | Files | Lines |
| --- | --- | --- |
| Library (`include/` and `src/`) | 136 | 13,655 |
| Tests (`test/`) | 162 | 32,504 |
| Gate, hooks and scripts (`tools/`) | 34 | 4,284 |
| Documentation (`docs/`) | 14 | 4,785 |

The tests have 2.4 lines for each line of the library.

### Tests of sueve

| Macro in `test/` | Uses |
| --- | --- |
| `TEST` | 1,721 |
| `TEST_F` | 37 |
| `TEST_P` | 13 |
| `TYPED_TEST` | 14 |
| `PROPERTY` | 14 |
| `BENCHMARK` | 11 |

- More than 80 cases check code that must not compile.
- The tests of the hooks and of the guard have 908 lines.
- The library has 2 `NOLINT` comments. The tests have none.
- [Limits](limits.md) has 74 sections.

### Gate

| Item | Value |
| --- | --- |
| Time of a full gate with 2 parallel jobs | 282 s to 717 s |
| Compilers that built sueve without a warning | MSVC, GCC 13.3, ClangCL |
| Other compile check | Android NDK 27 and 29 |
| Variants of a milestone | 8 with MSVC and 8 with GCC: static and shared, Debug and Release, exceptions on and off |

The agents recorded the values of this table. No person measured them again.

## Limits of the method

- **Agents wrote the tests.** The strict gate proves that a test case has checks. It does not prove that the checks find a fault.
- **The planted faults are manual.** An agent plants each fault and reports the result. No tool does mutation tests.
- **The maintainer did not read each line.** The maintainer read the specifications, the questions and the protected changes.
- **The reviewer is also an agent.** It can have the same blind areas as the agent that wrote the change.
- **The gate does not stop a person.** It protects against mistakes. See [Limits of the hooks](development.md#limits-of-the-hooks).
- **sueve is new.** It is six days old at this commit. Few projects use it.
- **A crash stops a run.** sueve does not isolate a test case in a process. Use [CTest discovery](build.md) for that.
- **The numbers are for one commit.** They are not updated for each change.

All other limits of the library are in [Limits](limits.md).

## What this means for you

- Use the user guide and [Limits](limits.md) as the contract. They describe what sueve does.
- Run the tests of sueve with your compiler before you depend on it. See [Work on sueve](development.md).
- Tell us about each fault that the tests of sueve did not find. Such a report is the best check of this method.
