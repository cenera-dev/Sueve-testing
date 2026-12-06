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
cmake -S . -B build/vs2026-clangcl -G "Visual Studio 18 2026" -A x64 -T ClangCL
```

### Check the tools with asturtool

`asturtool.toml` in the top folder names the tools that sueve needs.
`asturtool check` shows each tool that is missing or too old, and how to install it:

```sh
asturtool check
asturtool build --list
asturtool build test
```

| Profile | What it runs |
| --- | --- |
| `debug` | The configuration and the Debug build |
| `release` | The configuration and the Release build |
| `test` | The fast gate |
| `gate` | The full gate |

`tools/sueve_vs.py` finds Visual Studio, its CMake and its Clang tools with `vswhere`.
It finds clang-format and clang-tidy as the gate finds them.
Run its tests in Git Bash. They need Visual Studio 2026 with its C++ tools and its C++ Clang tools:

```sh
bash tools/sueve_vs_test.sh
```

## Build on Linux

```sh
cmake -S . -B build/gcc -DCMAKE_BUILD_TYPE=Debug
cmake --build build/gcc --parallel 2
```

## Test executables

The executables are in the folder `bin` of the build folder. Visual Studio adds a folder for each configuration.

| Executable | Contents |
| --- | --- |
| `sueve_tests` | All tests. It uses the object files of sueve, so it reaches private code |
| `sueve_public_tests` | The tests that use only public headers. It links the real library |
| `sueve_smoke` | Test cases that pass, fail and skip. A script compares the output |
| `sueve_process_*` | Small programs. A script checks their exit codes and their output. `sueve_process_failing_objects` uses the object files |
| `sueve_inventory_diff` | The tool of the gate that compares the test cases of two results files. See [Inventory](#inventory) |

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

CI has no Pierzu, so CI runs the full mode without the check `pierzu`:

```sh
cmake -DBUILD_DIR=build/vs2026 -DCONFIG=Debug -DPIERZU=OFF -P tools/sueve_gate.cmake
```

- The gate accepts `PIERZU=OFF` only in the full mode, and only when the environment variable `CI` is `true`. GitHub Actions sets it.
- The gate prints `pierzu: skipped (CI)`. A pass ends with `sueve gate: PASSED (CI, without pierzu)`.
- This run writes no record, and it keeps no results. It does not remove the record of an earlier full pass.
- The run prints the reasons why the change needs the user, also without a record.
- Thus the hook of `main` never accepts a commit because of this run. Run the full gate with Pierzu before you push a branch.

The full mode does these checks in this order. It stops at the first check that fails.

```mermaid
flowchart LR
  tree["arguments, tree, main"] --> build["build"]
  build --> names["names, clang-format"]
  names --> tidy["clang-tidy"]
  names --> scripts["test_count, inventory, smoke, process, compile"]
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
| `clang-tidy` | No warning in these files. A header needs a `.cpp` file that includes it. This check runs beside the next five checks |
| `test_count`, `smoke`, `process`, `compile` | The check scripts below |
| `inventory` | Compares the test cases with the base: a removed test case, a new skip and fewer checks need the user. See [Inventory](#inventory) |
| `pierzu` | A score of 90 or more, and no finding that the change makes new or worse (`pierzu check --changed-since`). No `.pierzu`, and a `pierzu.toml` with only the `SUEVE_API` line. An Info finding, such as unreadable code, is only a note |

The base is the newest commit of `main` that your branch has. Rebase before you merge, and run the gate again.

The gate finds the tools. A tool that it cannot find is a failure.
The last line is `sueve gate: PASSED`, `sueve gate: PASSED (fast)` or `sueve gate: FAILED (<check>)`.
The exit code is 0 only when all checks of the mode passed.
After a failure, the gate prints 40 lines of the check or fewer.
After a pass, one line gives the number of files or checks of each check.
A note in this line is a limit of the result. Tell it to the reviewer:

- Pierzu cannot read all code of a changed file, so it did not measure that code.
  One old finding of a file can hide new code of the same file.
- The change needs the user. The record of the gate gives the reasons of Pierzu and of the inventory. See [Changes that need the user](#changes-that-need-the-user).
- The base has no recorded results, so the inventory did not compare the test cases. See [Inventory](#inventory).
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
- The complete `clang-tidy` check has a limit of 30 minutes. A change of many test files can need more in the full mode, because clang-tidy checks 2 files or fewer at the same time (see [Parallel jobs](#parallel-jobs)).
- Pierzu does not measure the files in `test/`. A complex test function gives no warning and does not change the score.
- Pierzu does not see one test deleted and another test added in the same change, or a test renamed and emptied.
- Pierzu does not see one test switched off and another test switched on in the same change.
- Pierzu does not see a check switched off in `.clang-tidy`. The hook of `main` sends that change to the user.
- Pierzu does not see a function that moves into test code and changes in the same change.
- For all limits of the comparison, read the section "Checking a change" of `docs/known-limits.md` in the Pierzu repository.
- git does not show ignored files and files that are marked as unchanged. The gate checks them, but the note does not count them.
- The option `OneLineFormatOffRegex` in `.clang-format` can hide lines from the format check.
- clang-tidy checks a source with the compile definitions of one of its targets.
- A change of `.clang-format` or `.clang-tidy` does not check the files that did not change.

The gate needs Windows, `git` and `pierzu`. It also needs Visual Studio 2026 with its Clang tools.
You can also pass `-DCONFIG=Release`. The other variants are not part of the gate.

Do not change a file while the gate runs. The check `tree` finds the change and fails.

### Parallel jobs

The gate and the check scripts use 2 parallel jobs. `PARALLEL_JOBS` in `tools/sueve_check_support.cmake` sets this value.
Other programs use the same memory of the machine. Each build job and each clang-tidy process needs much memory.
When there is not sufficient memory, the machine can reset.

- Each build gives the value to `cmake --build --parallel`. MSBuild then builds 2 projects or fewer at the same time.
- clang-tidy checks 2 files or fewer at the same time. The next 2 files start when both files are complete.
- clang-tidy runs beside the check scripts. Thus 2 builds of projects and 2 clang-tidy processes can run at the same time.
- The environment variable `CMAKE_BUILD_PARALLEL_LEVEL` does not change the value.
- Environment variables of the compiler or of MSBuild can start more compilers, for example `CL=/MP` or `UseMultiToolTask`. The gate removes only `CL` and `_CL_`.
- With 2 jobs the gate needs more time. The limit of 30 minutes for each check script applies.

### Inventory

A change can make a failure go away without a fix: it removes, skips or weakens the test.
The check `inventory` finds this. It compares the results of the change with the results of the base.

```mermaid
flowchart LR
  count["test_count: strict runs with --results"] --> files["results of the change"]
  files --> diff["sueve_inventory_diff"]
  base[".git/sueve-gate/results/tree-BASE"] --> diff
  diff --> needs["record: the change needs the user"]
  files --> keep[".git/sueve-gate/results/tree-HEAD"]
```

1. The script `test_count` runs `sueve_tests` and `sueve_public_tests` with `--strict` and `--results`.
2. A full pass of Debug keeps these results files beside its record, in `.git/sueve-gate/results/tree-<tree>/`. `<tree>` is the tree of the commit.
3. The check `inventory` compares the results of the change with the kept results of the tree of the base.

GitHub merges a pull request with a new commit. When the branch had all commits of `main` of GitHub, this commit has the tree of the branch. Thus the kept results of the branch are the results of the new `main`.

The tool `sueve_inventory_diff` compares two results files. The build makes it with the tests:

```sh
build/vs2026/bin/Debug/sueve_inventory_diff base.json change.json
```

| Line | Meaning |
| --- | --- |
| `removed: Suite.Name` | The base has the test case. The change does not have it. A renamed test case is also removed |
| `new skip: Suite.Name` | The test case was skipped in the change. It was not skipped in the base |
| `fewer checks: Suite.Name: 14 before, 12 now` | The test case passed in both runs, with fewer checks in the change. `SUCCEED()` is not a check here |

| Exit code | Meaning |
| --- | --- |
| 0 | No change |
| 1 | One or more changes. Each change is one line on the standard output |
| 2 | Usage error, or the changed results file cannot be used: the tool cannot open it, or it is not valid JSON, damaged, incomplete or in another format |
| 3 | The base results file cannot be used in the same ways, or the runs have different filters. The tool checks the changed file first |

A change that the tool finds does not fail the gate. The gate passes and writes each line in its record, after `inventory sueve_tests:` or `inventory sueve_public_tests:`.
The hook of `main` then refuses the merge without the user. See [Changes that need the user](#changes-that-need-the-user).
A deliberate removal is thus possible: the user reads the list and accepts the commit.

When the base has no kept results, the gate passes with a note and does not compare. The next full pass of Debug keeps its results.
When the tool gives the exit code 3, the gate passes, and the record gets the reason `inventory <executable>: not compared with the base: <text>`.
A change can cause this, for example with a new results format or another filter. So the user decides, and the gate does not block.

The strict runs of the gate already fail for each skip. So in the gate, a new skip fails `test_count` before the inventory runs.
The line `new skip` is for other uses of the tool.
For the limits, see [Inventory of the gate](limits.md#inventory-of-the-gate).

## Hooks

The hooks run the gate without a decision of the person or the agent that makes the change.
They protect against mistakes. They do not stop a person who wants to bypass them.
A clone does not have the hooks. Only the maintainer installs them, in one repository and all its worktrees.

```mermaid
flowchart LR
  commit["git commit"] --> pre["pre-commit: fast gate"]
  pre --> stamp["stamp"]
  stamp --> msg["commit-msg"]
  msg --> branch["work branch"]
  branch --> full["full gate"]
  full --> record["record"]
  record --> main_hook["reference-transaction"]
  main_hook --> main["main"]
  user["the user accepts"] -.-> main_hook
  github["main of GitHub"] -.-> main_hook
```

| File in `tools/hooks/` | What it does |
| --- | --- |
| `pre-commit`, `pre-merge-commit` | Runs the fast gate of the worktree. After a pass, it writes a stamp with the hash of the files |
| `commit-msg` | Refuses the commit without this stamp. git ignores a `pre-commit` hook that a signal stops |
| `reference-transaction` | Refuses to move `main` to a commit without a record of the full gate, and to a change that needs the user. Accepts a commit that is on `main` of GitHub |
| `sueve_gate_rules.sh` | The rules that the hooks share |
| `sueve_claude_guard.py` | Refuses commands of Claude Code that switch off the hooks |
| `sueve_hooks.sh` | Installs, checks and removes the hooks |
| `sueve_hooks_test.sh`, `sueve_claude_guard_test.sh` | The tests of the hooks and of the guard |

A full pass with `CONFIG=Debug` writes a record for `HEAD` in the folder `.git/sueve-gate`.
It writes no record when a file is not committed, when `HEAD` is detached, or when `HEAD` moved.
A new full run that can write the record first removes the old one.
The line `record:` in the output gives the result. An amended or rebased commit needs a new full pass.

### Install the hooks

Run these commands in Git Bash, in the main worktree. `install` and `check` read the committed files of `main`.

```sh
sh tools/hooks/sueve_hooks.sh install
sh tools/hooks/sueve_hooks.sh check
sh tools/hooks/sueve_hooks.sh uninstall
```

`install` does not replace a hook of another tool. `check` compares the installed hooks with `main`.
Run `install` again after each change of a hook on `main`.

The guard is a `PreToolUse` hook of Claude Code in `.claude/settings.json`, for the tools `Bash` and `PowerShell`:

```json
{
  "type": "command",
  "shell": "bash",
  "command": "test -d \"$CLAUDE_PROJECT_DIR/.git\" && test ! -e \"$CLAUDE_PROJECT_DIR/.git/hooks/sueve_gate_rules.sh\" || python -I \"$CLAUDE_PROJECT_DIR/tools/hooks/sueve_claude_guard.py\"",
  "timeout": 30,
  "onFailure": "block"
}
```

The guard does nothing in a clone without the installed hooks.
In that clone, the command does not start Python.
In a repository with the installed hooks, and in a linked worktree, the guard needs Python 3.11 or later.
`python` on the `PATH` of Git Bash must start it.
When the guard cannot start or has an error, Claude Code blocks each call of `Bash` and `PowerShell`.
On Windows, `python` can be the stub of the Microsoft Store. The stub does not start Python.
Find the program in Git Bash with `type -a python`.
PowerShell cannot read the command, so `shell` is `bash`.

Run the tests of the guard in Git Bash:

```sh
bash tools/hooks/sueve_claude_guard_test.sh
```

### Work with the hooks

1. Commit on a work branch. The fast gate runs. Give the command a long timeout.
   When all staged files are Markdown files, only the name check runs. Run `pierzu check . --changed-since main` yourself.
2. Get the newest `main`: run `git pull --ff-only` in the main worktree. Then rebase onto `main`. A rebase, a cherry-pick and a revert do not run the gate.
3. Run the full gate in the worktree of the branch. Read the line `record:`.
4. The user pushes the branch, and a pull request goes to `main`. See [Pull requests](#pull-requests).
5. The user merges the pull request on GitHub after CI passes. Then `git pull --ff-only` in the main worktree moves `main`.

The user can also merge locally with `git merge --ff-only` in the main worktree. When the hook refuses it, no file changes.

### Main of GitHub

`git pull --ff-only` moves the local `main` to a commit that GitHub merged. That commit has no local record.
The hook accepts the commit when all these conditions are true:

1. The commit contains the local `main`.
2. The commit is in `origin/main`, the remote-tracking branch.
3. `git ls-remote` reads the branch `refs/heads/main` of `https://github.com/cenera-dev/Sueve-testing.git`, and that commit contains the new commit.
   `git ls-remote` runs outside the repository, without the configuration of the repository and the global configuration.

The branch protection of `main` and CI on GitHub decided about this commit. The local rules do not apply to it, also not to protected files.
The hook uses the network only for a commit that is in `origin/main`. For each other commit, the local rules apply.
When `main` of GitHub moved after the fetch, or the hook cannot read it, the local rules decide. Then fetch again and pull again.

```sh
git pull --ff-only
```

### Changes that need the user

The hook of `main` refuses these changes, also with a record:

- A change of `tools/`, `cmake/`, `.claude/`, `.github/` or `test/bootstrap/expected_smoke_output.txt`.
- A change of a `.clang-tidy`, `.clang-format` or `.gitattributes` file.
- A new line with `NOLINT`, a disabled warning or `SKIP(`. A moved line is also a new line. Markdown files are free.
- A change that Pierzu sends to a person: a new `pierzu-ignore`, a switched-off lint, a skipped or removed test, or a changed `pierzu.toml`.
  The gate passes and writes the reasons in the record, after the line of the commit. The hook shows them.
- A change that removes a test case, skips a test case or gives a test case fewer checks, or whose results the inventory cannot compare with the base. See [Inventory](#inventory).
  The gate writes these reasons in the record in the same way.

The branch `review/<name>` is for these changes. On other branches, `pre-commit` refuses them early.
The hook of `main` does not use the branch name, because each agent can make a branch.

In the flow with pull requests, the user accepts such a change with the merge on GitHub.
For a local merge, the user reads the change. Then the user accepts one commit. This is only for the user, and not for an agent.
Get the hash one time. Use this hash in each command, because the branch can move:

```sh
commit=$(git rev-parse review/tools-example)
git diff main $commit
SUEVE_USER_ACCEPTS=$commit git merge --ff-only $commit
```

The value is the hash of the commit, with 7 characters or more. For another commit, the variable has no effect.
The commit also needs its record. The gate that checks the change is the gate of the change:
read changes of `tools/` and `cmake/` with care.

To move `main` without the hooks, for example to a commit of another server:

```sh
git -c core.hooksPath=/dev/null merge --ff-only <commit>
```

### Limits of the hooks

- `git commit --no-verify` skips the fast gate, but not the hook of `main`.
- `core.hooksPath`, also in a variable or a configuration file, switches off all hooks.
- A program can write the files of `.git`: a record, a stamp, a hook or the hash of `main`.
- When the system kills `reference-transaction`, git moves `main`. When it kills `commit-msg`, git makes the commit.
- When a signal stops `pre-commit`, the gate can continue. Wait for its end before the next commit.
- The fast gate checks the files on disk. They can be different from the staged files.
- Only the last commit of a merge has a record. The commits before it can be broken.
- The guard of Claude Code reads only the text of a command. It does not read scripts and other programs.
- The guard blocks a command with more than about 490 levels of `$(...)` in quotes. The limit depends on the version of Python.
- The rules find new lines. They do not find a lower limit in other files. The [inventory](#inventory) finds a removed test case.
- The hooks do not let you make or delete `main`. Use the command without the hooks.
- The hook trusts `main` of GitHub. The branch protection and the required checks on GitHub decide what gets there. A person with the rights to bypass them can put any commit there.
- CI does not run Pierzu. Only the local full gate of the branch runs it. The pull request shows the gate line of that run, but GitHub cannot check this line.
- CI does not compare the test cases with the base, because CI has no kept results. Only the local full gate runs the [inventory](#inventory).
- The URL of GitHub is in `sueve_gate_rules.sh`. The system configuration of git and the environment still apply to `git ls-remote`. A change of them can send it to another server.
- A proxy in the global configuration of git does not apply to `git ls-remote` of the hook. Without the network, the local rules decide.
- A program can write `origin/main` and the objects of git. The hook asks GitHub for its `main`, so a changed `origin/main` alone does not move `main`.
- `git fetch origin main:main` moves `main` before `origin/main`. Then the local rules apply. Use `git pull --ff-only`.
- Without the network, `git pull` cannot get commits. A merge of `origin/main` then follows the local rules.
- The hook waits up to 60 seconds for GitHub. During that time, git holds the lock of `main`, and other commands that change `main` fail.

## Pull requests

A change goes to `main` of GitHub through a pull request. Only the user merges it.

```mermaid
flowchart LR
  commit["commit on work/ or review/"] --> gate["local full gate with Pierzu"]
  gate --> push["the user pushes the branch"]
  push --> pr["pull request"]
  pr --> ci["CI"]
  ci --> merge["the user merges on GitHub"]
  merge --> pull["git pull --ff-only"]
```

1. Rebase the branch onto the newest `main`. Run the full gate with Pierzu. Read the lines `record:` and `sueve gate: PASSED`.
2. Ask the user to push the branch. Give the command:

   ```sh
   git push -u origin work/core-example
   ```

   After a rebase of a branch that is on GitHub, the command is `git push --force-with-lease origin work/core-example`.
3. Open the pull request with `gh`, or the user opens it. The title is the line of the commit. The body has the fields of `.github/pull_request_template.md`:

   ```sh
   gh pr create --base main --head work/core-example --title "[CORE] Add an example" --body-file body.md
   ```

4. CI runs. The user reads the pull request and merges it after CI passes. An agent never merges.
5. Run `git pull --ff-only` in the main worktree. Then remove the worktree and the branch.

| Field of the pull request | Content |
| --- | --- |
| Level | Low, Medium, High or Human review, and the reason |
| Gate | The last three lines of the local full gate with Pierzu: the line with the time, the line `record:` and the line `sueve gate: PASSED` |
| Faults | Each planted fault and the test that found it |
| Review | The result of `/code-review` and `/simplify` |

## CI

CI runs on runners of GitHub. The workflows are in `.github/workflows/`. They use only actions of GitHub, with a fixed commit.

| Workflow | When | Jobs |
| --- | --- | --- |
| `pr.yml` | Each pull request to `main`, and each push to `main` | The full gate without Pierzu on Windows (MSVC Debug). GCC 13 on Ubuntu 24.04 and Apple Clang on macOS 26, Debug and Release |
| `nightly.yml` | Each night, and by hand (`workflow_dispatch`) | All variants: MSVC, GCC and Apple Clang, static and shared, Debug and Release, exceptions on and off. ClangCL Debug and Release |

- The Windows runner is `windows-2025-vs2026`, with Visual Studio 2026 and its Clang tools.
- The Linux and macOS jobs build with Ninja, `-Wall -Wextra` and `CMAKE_COMPILE_WARNING_AS_ERROR`. Then they run the scripts `test_count`, `smoke`, `process` and `compile`.
- The variants of Windows build with `-warnAsError` and run the same four scripts.
- For a pull request, the gate compares the change with the first parent of the merge commit of GitHub. For a push, it compares with `main` before the push.
- The step `Changes that need the user` shows the protected files and the lines that can weaken a check, with the rules of the hook. It gives a warning and does not fail the job. Read it before the merge.
- After a failure of the gate, the job keeps the logs of the gate for 7 days.
- On macOS, the build must pass. The checks `test_count`, `smoke`, `process` and `compile` are optional: a failed check does not fail the job.
- On macOS, 8 early-exit checks of `process` fail. There, the C++ runtime destroys the list of test cases after the exit function of the test, so the run passes.

To run the same commands on Linux:

```sh
cmake -S . -B build/ci -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=g++-13 "-DCMAKE_CXX_FLAGS=-Wall -Wextra" -DCMAKE_COMPILE_WARNING_AS_ERROR=ON
cmake --build build/ci --parallel 2
cmake -DBUILD_DIR=build/ci -DCONFIG=Debug -P tools/sueve_check_test_count.cmake
```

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
| `sueve_check_test_count.cmake` | Each test case of the two test executables runs and passes. Both executables also pass with `--reporter=agent --strict`, and write their results to `sueve_inventory/<configuration>/` in the build folder. CMake lists each source file |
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
