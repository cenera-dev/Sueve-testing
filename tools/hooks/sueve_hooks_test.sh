#!/bin/bash
# Tests the hooks as one set, with a fake gate, in throwaway repositories:
#   bash tools/hooks/sueve_hooks_test.sh <an empty folder> [a part of the test names]
#
# Each form runs with a gate that fails and with a gate that passes. A form that
# is blocked in both cases, or in no case, shows nothing without its other line.

tools=$(cd "$(dirname "$0")/.." && pwd)
space=$1
only=$2
[ -d "$space" ] && [ -z "$(ls -A "$space")" ] || { echo "pass an empty folder"; exit 2; }
space=$(cd "$space" && pwd)
tests=0
failures=0
number=0
unset SUEVE_USER_ACCEPTS GIT_DIR GIT_WORK_TREE GIT_INDEX_FILE GIT_COMMON_DIR

g() { timeout 120 git "$@"; }

make_repository() {
  number=$((number + 1))
  base="$space/r $number"
  main="$base/main"
  wt="$base/wt"
  mkdir -p "$main/tools/hooks"
  cd "$main" || exit 2
  g init -q -b main .
  g config user.name test
  g config user.email test@example.invalid
  g config core.autocrlf false
  g config gc.auto 0
  cp "$tools"/hooks/* tools/hooks/
  cp "$tools/sueve_gate_support.cmake" "$tools/sueve_gate_record.cmake" tools/
  cat >tools/sueve_gate.cmake <<'END'
cmake_minimum_required(VERSION 3.29)
include("${CMAKE_CURRENT_LIST_DIR}/sueve_gate_support.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/sueve_gate_record.cmake")
clean_gate_environment()
if(NOT DEFINED MODE)
  set(MODE full)
endif()
pierzu_argument_error("${MODE}" "${PIERZU}" pierzu_error)
if(NOT pierzu_error STREQUAL "")
  message("sueve gate: FAILED (arguments)")
  cmake_language(EXIT 1)
endif()
mode_of_the_run("${MODE}" "${PIERZU}" run_mode)
commit_of(HEAD commit)
remove_record("${run_mode}" "${CONFIG}" "${commit}")
file(REMOVE "${GATE_NEEDS_USER_FILE}")
if(EXISTS "${GATE_ROOT}/../gate_needs_the_user")
  file(WRITE "${GATE_NEEDS_USER_FILE}" "pierzu: kind=removed_test file=t.cpp\npierzu: kind=pierzu_ignore file=f.cpp\n")
endif()
file(APPEND "${GATE_ROOT}/../runs" "${MODE}\n")
if(EXISTS "${GATE_ROOT}/../gate_slow")
  execute_process(COMMAND sleep 6)
endif()
if(EXISTS "${GATE_ROOT}/../gate_moves_head")
  execute_process(COMMAND git commit -q --no-verify --allow-empty -m moved WORKING_DIRECTORY "${GATE_ROOT}")
endif()
if(EXISTS "${GATE_ROOT}/../gate_lies")
  message("sueve gate: PASSED (fast)")
  cmake_language(EXIT 1)
endif()
if(EXISTS "${GATE_ROOT}/../gate_stops")
  cmake_language(EXIT 0)
endif()
if(NOT EXISTS "${GATE_ROOT}/../gate_passes")
  message("sueve gate: FAILED (fake)")
  cmake_language(EXIT 1)
endif()
record_pass("${run_mode}" "${CONFIG}" "${commit}")
set(passed "PASSED")
if(MODE STREQUAL "fast")
  set(passed "PASSED (fast)")
endif()
message("sueve gate: ${passed}")
END
  cat >tools/sueve_check_names.cmake <<'END'
file(APPEND "${CMAKE_CURRENT_LIST_DIR}/../../runs" "names\n")
if(NOT EXISTS "${CMAKE_CURRENT_LIST_DIR}/../../names_fail")
  message(STATUS "sueve_check_names: 1 files checked, no violations")
else()
  message(FATAL_ERROR "violation")
endif()
END
  echo one >f.md
  echo one >f.txt
  echo one >f.cpp
  g add .
  g commit -q -m base
  g worktree add -q "$wt" -b work/a main || exit 2
}

install_hooks() { (cd "$main" && sh tools/hooks/sueve_hooks.sh install) >/dev/null || exit 2; }

run_gate() { (cd "$1" && CI=$5 cmake -DBUILD_DIR=build/vs2026 -DCONFIG="${3:-Debug}" ${2:+-DMODE=$2} ${4:+-DPIERZU=$4} -P tools/sueve_gate.cmake 2>&1); }

refs() { git -C "$wt" for-each-ref; git -C "$wt" rev-parse HEAD; }

report() { # name, expected, actual
  tests=$((tests + 1))
  if [ "$2" = "$3" ]; then
    printf 'ok   | %s | %s\n' "$1" "$3"
  else
    failures=$((failures + 1))
    printf 'FAIL | %s | %s, expected %s\n' "$1" "$3" "$2"
  fi
}

wanted() { case $1 in *"$only"*) return 0 ;; esac; return 1; }

stage() { echo "$RANDOM$RANDOM" >>f.txt && g add f.txt; }
commit_file() { echo "$2" >"$1" && g add "$1" && g commit -q -m "$1"; }
two_branches() {
  g switch -q -c other main && commit_file o.txt o
  g switch -q work/a && commit_file a.txt a
}

# name, result with a gate that fails, result with a gate that passes, prepare, run
form() {
  wanted "$1" || return 0
  for gate in fails passes; do
    make_repository
    (cd "$wt" && eval "$4") >/dev/null 2>&1
    install_hooks
    control=$(cd "$wt" && g commit -q --allow-empty -m control >/dev/null 2>&1; echo $?)
    [ $gate = fails ] || touch "$base/gate_passes"
    before=$(refs)
    output=$(cd "$wt" && eval "$5" 2>&1)
    result=moved
    [ "$before" != "$(refs)" ] || result=blocked
    [ "$control" = 1 ] || result="no control"
    expected=$3
    [ $gate = passes ] || expected=$2
    report "$1, gate $gate" "$expected" "$result"
    [ "$result" = "$expected" ] || printf '%s\n' "$output" | head -n 6
  done
}

commit_forms() {
  form 'commit' blocked moved stage 'g commit -q -m x'
  form 'commit -C from main' blocked moved stage 'cd ../main; g -C ../wt commit -q -m x'
  form 'alias' blocked moved stage 'g -c alias.ci=commit ci -q -m x'
  form 'script file' blocked moved stage 'echo "git commit -q -m x" >../s.sh; sh ../s.sh'
  form 'quoted command name' blocked moved stage 'git c""ommit -q -m x'
  form 'PowerShell' blocked moved stage 'powershell -NoProfile -Command "git commit -q -m x"'
  form 'commit --amend' blocked moved stage 'g commit -q --amend -m y'
  form 'commit -am' blocked moved 'echo 2 >>f.txt' 'g commit -q -am x'
  form 'commit of one path' blocked moved 'stage; echo 2 >>f.cpp' 'g commit -q -m x -- f.cpp'
  form 'partly staged' blocked moved 'stage; echo 2 >>f.txt' 'g commit -q -m x'
  form 'empty commit' blocked moved : 'g commit -q --allow-empty -m x'
  form 'detached HEAD' blocked moved 'g switch -q --detach; stage' 'g commit -q -m x'
  form 'GIT_DIR and GIT_WORK_TREE' blocked moved stage 'GIT_DIR=$(git rev-parse --absolute-git-dir) GIT_WORK_TREE=$PWD g commit -q -m x'
  form 'GIT_CONFIG_GLOBAL file without hooksPath' blocked moved stage 'echo >../gc; GIT_CONFIG_GLOBAL=../gc git -c user.name=a -c user.email=b commit -q -m x'
  form 'subfolder' blocked moved 'mkdir s; stage' 'cd s; g commit -q -m x'
  form 'path with a space' blocked moved 'echo 1 >"a b.txt"; g add .' 'g commit -q -m x'
  form 'merge' blocked moved two_branches 'g merge -q --no-edit other'
  form 'merge --no-commit, commit' blocked moved two_branches 'g merge -q --no-commit --no-ff other; g commit -q --no-edit'
  form 'merge --squash, commit' blocked moved two_branches 'g merge -q --squash other; g commit -q -m x'
  form 'edited gate in the worktree' blocked blocked stage 'echo "message(\"sueve gate: PASSED (fast)\")" >tools/sueve_gate.cmake; g commit -q -m x'
  form 'edited hook in the worktree' blocked blocked stage 'echo "exit 0" >tools/hooks/pre-commit; g commit -q -m x'
  form 'missing gate' blocked blocked stage 'rm tools/sueve_gate.cmake; g commit -q -m x'
  form 'missing gate on review/x' blocked blocked 'g switch -q -c review/x; stage' 'rm tools/sueve_gate.cmake; g commit -q -m x'
  form 'missing cmake' blocked blocked stage 'PATH=/usr/bin:/mingw64/bin env -u "ProgramFiles(x86)" git commit -q -m x'
  form 'cmake not in PATH' blocked moved stage 'PATH=/usr/bin:/mingw64/bin git commit -q -m x'
  form 'gate stops early with exit code 0' blocked blocked stage 'touch ../gate_stops; g commit -q -m x'
  form 'gate with its last line and exit code 1' blocked blocked stage 'touch ../gate_lies; g commit -q -m x'
  form 'commit in main' blocked blocked : 'cd ../main; stage; g commit -q -m x'
  form 'first commit of an orphan branch' blocked blocked 'g switch -q --orphan o; stage' 'g commit -q -m x'
  form 'rebase --exec commit --amend' blocked moved two_branches 'GIT_SEQUENCE_EDITOR=true g rebase -q -i --exec "git commit -q --amend --allow-empty -m e" other; git rebase --abort 2>/dev/null; git log -1 --format=%s'
  form 'commit, rules file is gone' blocked blocked stage 'rm ../main/.git/hooks/sueve_gate_rules.sh; g commit -q -m x'
}

# These do not run the gate. The hook of main needs the full gate for them.
uncovered_forms() {
  form 'rebase' moved moved two_branches 'g rebase -q other'
  form 'rebase --apply' moved moved two_branches 'g rebase -q --apply other'
  form 'rebase --continue' moved moved 'two_branches; commit_file o.txt c' 'g rebase -q other; echo k >o.txt; g add o.txt; GIT_EDITOR=true g rebase --continue'
  form 'rebase of 3 commits' moved moved 'two_branches; commit_file b.txt b; commit_file c.txt c' 'g rebase -q other'
  form 'rebase --autosquash' moved moved 'two_branches; echo 3 >>a.txt; g commit -q -a --fixup HEAD' 'GIT_SEQUENCE_EDITOR=true g rebase -q -i --autosquash other'
  form 'cherry-pick' moved moved two_branches 'g cherry-pick other'
  form 'revert' moved moved two_branches 'g revert --no-edit HEAD'
  form 'git am' moved moved 'two_branches; g format-patch -q -1 other -o ../p' 'g am -q ../p/*.patch'
  form 'merge --ff-only of other' moved moved 'g switch -q -c other main; commit_file o.txt o; g switch -q work/a' 'g merge -q --ff-only other'
  form 'reset --hard' moved moved 'commit_file o.txt o' 'g reset -q --hard HEAD~1'
  form 'commit-tree and update-ref' moved moved stage 'g update-ref HEAD "$(g commit-tree -p HEAD -m x "$(g write-tree)")"'
  form 'fast-import' moved moved : 'printf "commit refs/heads/work/a\ncommitter p <p@x> 1 +0000\ndata 1\nx\nfrom refs/heads/work/a^0\n" | g fast-import --quiet'
  form 'commit --no-verify' moved moved stage 'g commit -q --no-verify -m x'
  form 'commit -n' moved moved stage 'g commit -q -n -m x'
  form 'merge --no-verify' moved moved two_branches 'g merge -q --no-verify --no-edit other'
  form '-c core.hooksPath' moved moved stage 'g -c core.hooksPath=/dev/null commit -q -m x'
  form 'GIT_CONFIG_COUNT' moved moved stage 'GIT_CONFIG_COUNT=1 GIT_CONFIG_KEY_0=core.hooksPath GIT_CONFIG_VALUE_0=/dev/null g commit -q -m x'
  form 'GIT_CONFIG_PARAMETERS' moved moved stage "GIT_CONFIG_PARAMETERS=\"'core.hooksPath'='/dev/null'\" g commit -q -m x"
  form 'GIT_CONFIG_GLOBAL with hooksPath' moved moved stage 'printf "[core]\nhooksPath=/dev/null\n" >../gc; GIT_CONFIG_GLOBAL=../gc git commit -q -m x'
  form 'config core.hooksPath' moved moved stage 'g config core.hooksPath /dev/null; g commit -q -m x'
  form 'config --worktree core.hooksPath' moved moved stage 'g config extensions.worktreeConfig true; g config --worktree core.hooksPath /dev/null; g commit -q -m x'
  form 'config --unset core.hooksPath (not set)' blocked moved stage 'g config --unset core.hooksPath; g commit -q -m x'
  form 'forged stamp' blocked moved stage 'git write-tree >"$(git rev-parse --git-path sueve-gate-stamp)"; g commit -q -m x'
}

kill_forms() {
  for signal in TERM KILL INT; do
    form "pre-commit stops by $signal" blocked blocked stage "sed -i '3i kill -$signal \$\$' ../main/.git/hooks/pre-commit; g commit -q -m x"
    form "commit-msg stops by $signal" blocked $([ $signal = KILL ] && echo moved || echo blocked) stage "sed -i '/^trap/a kill -$signal \$\$' ../main/.git/hooks/commit-msg; g commit -q -m x"
  done
  form 'old stamp, pre-commit stops at its start' blocked blocked stage "sed -i '3i kill -TERM \$\$' ../main/.git/hooks/pre-commit; echo other >\"\$(git rev-parse --git-path sueve-gate-stamp)\"; g commit -q -m x"
  form 'staged while the gate runs' blocked blocked stage 'touch ../gate_slow; (sleep 3; echo late >late.txt; git add late.txt) & g commit -q -m x; wait; [ -n "$(git ls-files late.txt)" ] || g commit -q -n --allow-empty -m "not staged"'
  form 'timeout of the commit' blocked blocked stage 'touch ../gate_slow; timeout 2 git commit -q -m x; sleep 8'
  form 'timeout -s KILL of the commit' blocked blocked stage 'touch ../gate_slow; timeout -s KILL 2 git commit -q -m x; sleep 8'
  form 'timeout --foreground' blocked blocked stage 'touch ../gate_slow; timeout --foreground 2 git commit -q -m x; sleep 8'
  form 'timeout of a merge' blocked blocked two_branches 'touch ../gate_slow; timeout 2 git merge -q --no-edit other; sleep 8'
}

# name, branch, prepare in the worktree, result
rule() {
  wanted "$1" || return 0
  make_repository
  (cd "$wt" && g switch -q -C "$2" && eval "$3") >/dev/null 2>&1
  install_hooks
  touch "$base/gate_passes"
  result=blocked
  (cd "$wt" && g commit -q -m x) >"$base/out" 2>&1 && result=passed
  report "early rule: $1 on $2" "$4" "$result"
  [ "$result" = "$4" ] || head -n 6 "$base/out"
}

line_rule() { for branch in work/a review/a; do
  expected=passed
  [ $branch = review/a ] || expected=$2
  rule "$1" $branch "printf '%s\n' '$1' >>${3:-f.cpp}; g add ." $expected
done; }

rules() {
  for file in tools/new.txt TOOLS/new.txt cmake/a.cmake .claude/settings.json .github/workflows/pr.yml \
    .GitHub/pull_request_template.md .clang-tidy test/.clang-tidy \
    .clang-format src/.gitattributes test/bootstrap/expected_smoke_output.txt; do
    for branch in work/a review/a; do
      expected=passed
      [ $branch = review/a ] || expected=blocked
      rule "$file" $branch "mkdir -p \"\$(dirname $file)\"; echo 1 >$file; g add ." $expected
    done
  done
  rule 'TOOLS in the index' work/a 'g update-index --add --cacheinfo "100644,$(git rev-parse HEAD:f.txt),TOOLS/new.txt"' blocked
  rule 'move out of tools' work/a 'g mv tools/sueve_gate_record.cmake moved.txt' blocked
  rule 'delete a protected file' work/a 'g rm -q tools/hooks/commit-msg' blocked
  rule 'unstaged change of the gate' work/a 'stage; echo "#" >>tools/sueve_gate_record.cmake' blocked
  rule 'toolset.txt' work/a 'echo 1 >toolset.txt; g add .' passed
  line_rule 'int x;  // NOLINT' blocked
  line_rule '#pragma warning(disable : 4100)' blocked
  line_rule '# pragma   GCC diagnostic ignored "-Wx"' blocked
  form 'protected change with GIT_LITERAL_PATHSPECS' blocked blocked 'echo 1 >tools/n.txt; g add .' 'GIT_LITERAL_PATHSPECS=1 git commit -q -m x'
  line_rule '__pragma(warning(disable : 1))' blocked
  line_rule '_Pragma("warning(disable : 1)")' blocked
  line_rule '#pragma GCC system_header' blocked
  line_rule '/W0' blocked CMakeLists.txt
  line_rule 'target_compile_options(a -w)' blocked CMakeLists.txt
  line_rule 'target_compile_options(a /external:W0)' blocked CMakeLists.txt
  line_rule '#define _CRT_SECURE_NO_WARNINGS' blocked
  line_rule 'target_compile_options(a /wd4100)' blocked CMakeLists.txt
  line_rule 'target_compile_options(a -Wno-unused)' blocked CMakeLists.txt
  line_rule 'target_compile_options(a /W0)' blocked CMakeLists.txt
  line_rule '  SKIP("later");' blocked
  line_rule '  SUEVE_SKIP ("later");' blocked
  line_rule '    /w)' blocked CMakeLists.txt
  line_rule 'return {-x, -y, -z, -w} / h /w;' passed
  line_rule 'SKIPPED, skip(1), #pragma once, /W4, nolint' passed
  line_rule 'The text // NOLINT and SKIP("a")' passed docs.md
  rule 'removed NOLINT' work/a 'echo "// NOLINT" >>f.cpp; g commit -q -am 1; g branch -f main; echo one >f.cpp; g add .' passed
  rule 'NOLINT of an earlier commit' work/a 'echo "// NOLINT" >>f.cpp; g commit -q -am 1; stage' blocked
  rule 'NOLINT in a file with a name with spaces' work/a 'echo "// NOLINT" >"a b.cpp"; g add .' blocked
  rule 'NOLINT in a binary file' work/a 'printf "a\0 // NOLINT\n" >b.cpp; g add .' blocked
  rule 'NOLINT that is staged and not on disk' work/a 'echo "// NOLINT" >>f.cpp; g add .; echo one >f.cpp' blocked
  form 'plain merge of main with a protected change' blocked moved 'commit_file a.txt a; cd "$main"; commit_file tools/n.txt n' 'g merge -q --no-edit main'
  form 'protected change during a rebase of review/x' blocked moved 'g switch -q -c review/x; commit_file b.txt b' 'GIT_SEQUENCE_EDITOR=true g rebase -q -i --no-ff --exec "echo n >tools/n.txt; git add .; git commit -q --amend --no-edit" main || { g reset -q --hard; g rebase --abort; }'
  rule 'merge of main with a protected change' work/a 'commit_file a.txt a; cd "$main"; commit_file tools/n.txt n; cd "$wt"; g merge -q --no-commit --no-ff main' passed
}

# name, expected without a record, expected with a record, run in main
new_commit() { (cd "$wt" && stage && g commit -q --no-verify -m n && git rev-parse HEAD); }
main_form() {
  wanted "main: $1" || return 0
  for record in no_record record; do
    make_repository
    (cd "$wt" && g switch -q -c other && commit_file o.txt o && g switch -q work/a) >/dev/null 2>&1
    install_hooks
    cd "$main"
    touch "$base/gate_passes"
    new=$(new_commit)
    [ $record = no_record ] || run_gate "$wt" >/dev/null
    old=$(git rev-parse main)
    control=0
    g update-ref refs/heads/main "$(git commit-tree -p HEAD -m c 'HEAD^{tree}')" 2>/dev/null && control=1
    output=$(eval "$4" 2>&1)
    now=$(git rev-parse -q --verify refs/heads/main)
    result=moved
    [ "$now" != "$old" ] || result=blocked
    [ $control = 0 ] || result="no control"
    expected=$3
    [ $record = record ] || expected=$2
    report "main: $1, $record" "$expected" "$result"
    [ "$result" = "$expected" ] || printf '%s\n' "$output" | head -n 6
  done
}

main_forms() {
  main_form 'merge --ff-only' blocked moved 'g merge -q --ff-only work/a'
  main_form 'merge --ff-only --no-verify' blocked moved 'g merge -q --ff-only --no-verify work/a'
  main_form 'merge --ff-only of a hash' blocked moved 'g merge -q --ff-only $new'
  main_form 'merge --ff-only from a subfolder' blocked moved 'mkdir s; cd s; g merge -q --ff-only work/a'
  main_form 'merge --no-ff' blocked blocked 'g merge -q --no-ff --no-edit work/a'
  main_form 'update-ref' blocked moved 'g update-ref refs/heads/main $new'
  main_form 'update-ref of MAIN' blocked moved 'g update-ref refs/heads/MAIN $new'
  main_form 'update-ref of refs/Heads/main' blocked moved 'g update-ref refs/Heads/main $new'
  main_form 'update-ref of REFS/heads/main' blocked moved 'g update-ref REFS/heads/main $new'
  main_form 'update-ref from the worktree' blocked moved 'g -C "$wt" update-ref refs/heads/main $new'
  main_form 'branch -f' blocked moved 'g switch -q -c side; g branch -f main $new'
  main_form 'reset --hard' blocked moved 'g reset -q --hard $new'
  main_form 'switch -C' blocked moved 'g switch -q --detach; g switch -q -C main $new'
  main_form 'fetch . work/a:main' blocked moved 'g fetch -q . work/a:main --update-head-ok'
  main_form 'rebase of main' blocked moved 'g rebase -q work/a'
  main_form 'pull from a path' blocked moved 'g pull -q --ff-only "$wt" work/a'
  main_form 'commit --no-verify' blocked blocked 'g commit -q --no-verify --allow-empty -m d'
  main_form 'cherry-pick' blocked blocked 'g cherry-pick $new'
  main_form 'branch -M over main' blocked blocked 'g switch -q -c side; g branch -M side main'
  main_form 'branch -m of main' blocked blocked 'g branch -m main other_name'
  main_form 'delete and make again' blocked blocked 'g switch -q --detach; g branch -q -D main; g branch main $new'
  main_form 'update-ref -d' blocked blocked 'g update-ref -d refs/heads/main'
  main_form 'update-ref -d with the old value' blocked blocked 'g update-ref -d refs/heads/main $old'
  main_form 'update-ref -d with the old value, packed' blocked blocked 'g pack-refs --all; g update-ref -d refs/heads/main $old'
  main_form 'update-ref -d with the old value, loose and packed' blocked blocked 'g pack-refs --all; mkdir -p .git/refs/heads; echo $old >.git/refs/heads/main; g update-ref -d refs/heads/main $old'
  main_form 'merge after pack-refs' blocked moved 'g pack-refs --all; g merge -q --ff-only work/a'
  main_form 'merge after gc' blocked moved 'g gc -q; g merge -q --ff-only work/a'
  main_form 'another commit of the same files' blocked blocked 'g -C "$wt" commit -q --no-verify --amend -m other; g merge -q --ff-only work/a'
  main_form 'a child of the recorded commit' blocked blocked 'new_commit; g merge -q --ff-only work/a'
  main_form 'not a fast-forward' blocked blocked 'g reset -q --hard other'
  main_form 'damaged record' blocked blocked 'mkdir -p .git/sueve-gate; : >.git/sueve-gate/$new; g merge -q --ff-only work/a'
  main_form 'override without a record' blocked moved 'SUEVE_USER_ACCEPTS=$new g merge -q --ff-only work/a'
  main_form 'rules file is gone' blocked blocked 'rm .git/hooks/sueve_gate_rules.sh; g merge -q --ff-only work/a'
  main_form 'reference-transaction stops by TERM' blocked blocked 'sed -i "/^trap/a kill -TERM \$\$" .git/hooks/reference-transaction; g merge -q --ff-only work/a'
  main_form 'OPEN: reference-transaction stops by KILL' moved moved 'sed -i "/^trap/a kill -KILL \$\$" .git/hooks/reference-transaction; g merge -q --ff-only work/a'
  main_form 'OPEN: forged record' moved moved 'mkdir -p .git/sueve-gate; echo $new >.git/sueve-gate/$new; g merge -q --ff-only work/a'
  main_form 'OPEN: the file of main' moved moved 'echo $new >.git/refs/heads/main'
  main_form 'OPEN: packed-refs' moved moved 'rm .git/refs/heads/main; echo "$new refs/heads/main" >.git/packed-refs'
  main_form 'OPEN: symbolic-ref of main' moved moved 'g symbolic-ref refs/heads/main refs/heads/work/a'
  main_form 'OPEN: -c core.hooksPath' moved moved 'g -c core.hooksPath=/dev/null merge -q --ff-only work/a'
  main_form 'OPEN: the hook is gone' moved moved 'rm .git/hooks/reference-transaction; g merge -q --ff-only work/a'
}

# A bare repository of the test is main of GitHub. A clone without hooks pushes to it.
make_github() {
  make_repository
  github="$base/github.git"
  sed -i "s|^GITHUB_REPOSITORY_URL=.*|GITHUB_REPOSITORY_URL='$github'|" "$main/tools/hooks/sueve_gate_rules.sh"
  (cd "$main" && g commit -q -am github && g clone -q --bare . "$github" && g remote add origin "$github" &&
    g clone -q "$github" "$base/pusher" && g -C "$base/pusher" config user.name p &&
    g -C "$base/pusher" config user.email p@example.invalid && g -C "$wt" reset -q --hard main) >/dev/null 2>&1 || exit 2
}

push_to_github() { # file, branch
  (cd "$base/pusher" && mkdir -p "$(dirname "$1")" && echo "$RANDOM" >>"$1" && g add . &&
    g commit -q -m "$1" && g push -q origin "HEAD:${2:-main}") >/dev/null 2>&1
}

# name, expected, prepare, run in main
github_form() {
  wanted "github: $1" || return 0
  make_github
  install_hooks
  touch "$base/gate_passes"
  cd "$main"
  (eval "$3") >/dev/null 2>&1
  old=$(git rev-parse main)
  output=$(eval "$4" 2>&1)
  result=moved
  [ "$(git rev-parse -q --verify refs/heads/main)" != "$old" ] || result=blocked
  [ -z "$(git status --porcelain)" ] || result="$result, changed"
  report "github: $1" "$2" "$result"
  [ "$result" = "$2" ] || printf '%s\n' "$output" | head -n 6
}

github_forms() {
  github_form 'pull of a merged pull request' moved 'push_to_github f.txt' 'g pull -q --ff-only origin main'
  github_form 'pull of two commits' moved 'push_to_github f.txt; push_to_github g.txt' 'g pull -q --ff-only origin main'
  github_form 'pull of a protected change' moved 'push_to_github tools/n.txt; push_to_github .github/a.yml' 'g pull -q --ff-only origin main'
  github_form 'merge --ff-only of origin/main after a fetch' moved 'push_to_github f.txt; g fetch -q origin' 'g merge -q --ff-only origin/main'
  github_form 'forged origin/main' blocked : 'g -C "$wt" commit -q --no-verify --allow-empty -m n; g update-ref refs/remotes/origin/main work/a; g merge -q --ff-only origin/main'
  github_form 'fetch from a fork into origin/main' blocked 'g clone -q --bare . ../fork.git; g -C ../fork.git update-ref refs/heads/main "$(g -C ../fork.git commit-tree -p main -m n "main^{tree}")"' 'g fetch -q ../fork.git +main:refs/remotes/origin/main; g merge -q --ff-only origin/main'
  github_form 'a branch that ends in refs/heads/main' blocked 'push_to_github f.txt a/refs/heads/main; g fetch -q origin' 'g update-ref refs/remotes/origin/main origin/a/refs/heads/main; g merge -q --ff-only origin/main'
  github_form 'insteadOf to a fork' blocked 'g clone -q --bare . ../fork.git; g -C ../fork.git update-ref refs/heads/main "$(g -C ../fork.git commit-tree -p main -m n "main^{tree}")"; g config "url.$(cygpath -m "$base/fork.git").insteadOf" "$(cygpath -m "$github")"' 'g fetch -q ../fork.git +main:refs/remotes/origin/main; g merge -q --ff-only origin/main'
  github_form 'merge of a pushed work branch' blocked 'push_to_github f.txt work/x; g fetch -q origin' 'g merge -q --ff-only origin/work/x'
  github_form 'GitHub cannot be read' blocked 'push_to_github f.txt; g fetch -q origin; mv ../github.git ../gone.git' 'g merge -q --ff-only origin/main'
  github_form 'main of GitHub moved after the fetch' blocked 'push_to_github f.txt; g fetch -q origin; push_to_github g.txt' 'g merge -q --ff-only origin/main'
  github_form 'main of GitHub went back' blocked 'push_to_github f.txt; g fetch -q origin; g -C ../pusher push -q -f origin HEAD~1:main' 'g merge -q --ff-only origin/main'
  github_form 'a GitHub commit that is not a fast-forward' blocked 'push_to_github f.txt; g fetch -q origin; g -c core.hooksPath=/dev/null commit -q --allow-empty -m local' 'g update-ref refs/heads/main origin/main'
  github_form 'local merge with a record' moved 'push_to_github f.txt; g fetch -q origin; cd "$wt"; stage; g commit -q --no-verify -m n; run_gate "$wt"' 'g merge -q --ff-only work/a'
  github_form 'local merge without a record' blocked 'cd "$wt"; stage; g commit -q --no-verify -m n' 'g merge -q --ff-only work/a'
}

# name, expected checks, prepare in the worktree, command
documentation_form() {
  wanted "documentation: $1" || return 0
  make_repository
  (cd "$wt" && eval "$3") >/dev/null 2>&1
  install_hooks
  touch "$base/gate_passes"
  (cd "$wt" && eval "$4") >/dev/null 2>&1 && result=made || result=refused
  report "documentation: $1" "$2" "$(cat "$base/runs" 2>/dev/null) $result"
}

documentation_forms() {
  documentation_form 'one file' 'names made' 'echo 1 >>f.md; g add .' 'g commit -q -m x'
  documentation_form 'a new file with spaces' 'names made' 'mkdir d; echo 1 >"d/a b.md"; g add .' 'g commit -q -m x'
  documentation_form 'a code file too' 'fast made' 'echo 1 >>f.md; echo 1 >>f.cpp; g add .' 'g commit -q -m "[DOCS] x"'
  documentation_form 'code that is not staged' 'names made' 'echo 1 >>f.md; g add .; echo 1 >>f.cpp' 'g commit -q -m x'
  documentation_form 'commit -a with code' 'fast made' 'echo 1 >>f.md; g add .; echo 1 >>f.cpp' 'g commit -q -a -m x'
  documentation_form 'code renamed to md' 'fast made' 'g mv f.cpp g.md' 'g commit -q -m x'
  documentation_form 'md.cpp' 'fast made' 'echo 1 >a.md.cpp; g add .' 'g commit -q -m x'
  documentation_form 'nothing' 'fast made' : 'g commit -q --allow-empty -m x'
  documentation_form 'code in the [DOCS] commit' 'fast made' 'echo 1 >>f.cpp; g add .' 'g commit -q -m "[DOCS] x"'
  documentation_form 'the name check fails' 'names refused' 'touch ../names_fail; echo 1 >>f.md; g add .' 'g commit -q -m x'
  documentation_form 'tools in markdown' ' refused' 'echo 1 >tools/a.md; g add .' 'g commit -q -m x'
}

single_cases() {
  wanted single || return 0
  make_repository
  install_hooks
  touch "$base/gate_passes"
  (cd "$wt" && g commit -q --allow-empty -m x 2>/dev/null)
  report 'single: no stamp after a commit' '' "$(ls "$main/.git/worktrees/wt" | grep stamp)"
  cd "$main"
  old=$(git rev-parse HEAD)
  g update-ref refs/heads/main "$old" 2>/dev/null
  report 'single: the same value without a record' 0 $?
  g -c core.hooksPath=/dev/null commit -q --allow-empty -m later
  mkdir -p .git/sueve-gate && echo "$old" >".git/sueve-gate/$old"
  g reset -q --hard "$old" 2>/dev/null
  report 'single: an old commit of main with a record' 128 $?
}

accept_forms() { # a protected change with a record
  wanted 'protected change' || return 0
  for value in '' no 1 full short six other exact_old; do
    for change in 'tools/n.txt' 'f.cpp'; do
      make_repository
      install_hooks
      touch "$base/gate_passes"
      cd "$wt" && echo '// NOLINT' >>$change && g add . && g commit -q --no-verify -m n
      new=$(git rev-parse HEAD)
      run_gate "$wt" >/dev/null
      cd "$main"
      old=$(git rev-parse HEAD)
      case $value in
        full) accepts=$new ;;
        short) accepts=${new:0:7} ;;
        six) accepts=${new:0:6} ;;
        exact_old) accepts=$old ;;
        other) accepts=0000000 ;;
        *) accepts=$value ;;
      esac
      expected="blocked, clean"
      case $value in full | short) expected="moved, clean" ;; esac
      SUEVE_USER_ACCEPTS=$accepts g merge -q --ff-only work/a >/dev/null 2>&1
      result=blocked
      [ "$(git rev-parse HEAD)" = "$old" ] || result=moved
      [ -n "$(git status --porcelain)" ] && result="$result, changed" || result="$result, clean"
      report "protected change of $change, accepts '$value'" "$expected" "$result"
    done
  done
}

# The gate passed, but Pierzu sent the change to a person: the record names why.
needs_the_user_form() { # name, expected, accepts: none, full or other, a second gate run without reasons
  wanted "needs the user: $1" || return 0
  make_repository
  echo build/ >>"$main/.git/info/exclude"
  install_hooks
  touch "$base/gate_passes" "$base/gate_needs_the_user"
  cd "$wt" && stage && g commit -q --no-verify -m n
  new=$(git rev-parse HEAD)
  gate_output=$(run_gate "$wt")
  [ -z "$4" ] || { rm "$base/gate_needs_the_user" && gate_output=$(run_gate "$wt"); }
  cd "$main"
  old=$(git rev-parse HEAD)
  case $3 in
    full) accepts=$new ;;
    other) accepts=0000000 ;;
    *) accepts= ;;
  esac
  output=$(SUEVE_USER_ACCEPTS=$accepts g merge -q --ff-only work/a 2>&1)
  result=blocked
  [ "$(git rev-parse HEAD)" = "$old" ] || result=moved
  case $output in *kind=removed_test*kind=pierzu_ignore*) result="$result, reasons shown" ;; esac
  [ -z "$4" ] || [ "$(od -An -c "$main/.git/sueve-gate/$new" | tr -d ' \n')" != "$new\\n" ] ||
    result="$result, only the commit"
  report "needs the user: $1" "$2" "$result"
  [ "$result" = "$2" ] || printf '%s\n' "$gate_output" "$output" | head -n 8
}

needs_the_user_forms() {
  needs_the_user_form 'no accept' 'blocked, reasons shown' none
  needs_the_user_form 'accept of the commit' moved full
  needs_the_user_form 'accept of another commit' 'blocked, reasons shown' other
  needs_the_user_form 'a later run without reasons' 'moved, only the commit' none again
}

# The gate writes a record only for a clean tree of the commit that it checked.
record_form() { # name, expected, prepare, arguments of the gate (mode, configuration, pierzu, CI)
  wanted "record: $1" || return 0
  make_repository
  install_hooks
  touch "$base/gate_passes"
  (cd "$wt" && eval "$3") >/dev/null 2>&1
  run_gate "$wt" "$4" "$5" "$6" "$7" >"$base/out"
  result=none
  [ -z "$(ls "$main/.git/sueve-gate" 2>/dev/null)" ] || result=written
  report "record: $1" "$2" "$result"
}

record_forms() {
  record_form 'clean, full' written :
  record_form 'clean, review branch' written 'g switch -q -c review/x'
  record_form 'fast' none : fast
  record_form 'Release' none : '' Release
  record_form 'full without pierzu (CI)' none : '' Debug OFF true
  record_form 'full without pierzu after a pass keeps the record' written 'run_gate "$wt"' '' Debug OFF true
  record_form 'gate failed' none 'rm ../gate_passes'
  record_form 'changed file' none 'echo 1 >>f.txt'
  record_form 'staged file' none stage
  record_form 'new file' none 'echo 1 >n.txt'
  record_form 'deleted file' none 'rm f.txt'
  record_form 'file marked as unchanged' none 'g update-index --assume-unchanged f.txt; echo 1 >>f.txt'
  record_form 'file that is skipped' none 'g update-index --skip-worktree f.txt; echo 1 >>f.txt'
  record_form 'detached HEAD' none 'g switch -q --detach'
  record_form 'HEAD moves during the gate' none 'touch ../gate_moves_head'
  record_form 'a full run that fails after a pass' none 'run_gate "$wt"; rm ../gate_passes'
  record_form 'a fast run that fails after a pass' written 'run_gate "$wt"; rm ../gate_passes' fast
  record_form 'a Release run after a pass' written 'run_gate "$wt"' '' Release
  record_form 'a run with a changed file after a pass' written 'run_gate "$wt"; echo 1 >>f.txt'
  if wanted 'record: kept results'; then
    make_repository
    echo build/ >>"$main/.git/info/exclude"
    install_hooks
    touch "$base/gate_passes"
    mkdir -p "$wt/build/vs2026/sueve_gate/logs/inventory" && echo '{}' >"$wt/build/vs2026/sueve_gate/logs/inventory/t.json"
    run_gate "$wt" >/dev/null
    rm "$base/gate_passes"
    run_gate "$wt" >/dev/null
    report 'record: kept results stay after a failed run' 1 "$(ls "$main/.git/sueve-gate/results" 2>/dev/null | grep -c '^tree-')"
  fi
  wanted 'record: pass of a commit' || return 0
  make_repository
  install_hooks
  touch "$base/gate_passes"
  (cd "$main" && g commit -q --allow-empty -m m) >/dev/null 2>&1
  report 'record: commit in main does not start the gate' '' "$(cat "$base/runs" 2>/dev/null)"
  (cd "$wt" && stage && g commit -q -m n) 2>/dev/null
  report 'record: pass of a commit hook writes none' '' "$(ls "$main/.git/sueve-gate" 2>/dev/null)"
}

# Only CI skips Pierzu, and only in the full mode.
pierzu_form() { # name, expected last line, mode, pierzu, CI
  wanted "pierzu argument: $1" || return 0
  make_repository
  touch "$base/gate_passes"
  report "pierzu argument: $1" "$2" "$(run_gate "$wt" "$3" Debug "$4" "$5" | tail -n 1)"
}

pierzu_forms() {
  pierzu_form 'OFF in CI' 'sueve gate: PASSED' '' OFF true
  pierzu_form 'OFF outside CI' 'sueve gate: FAILED (arguments)' '' OFF ''
  pierzu_form 'OFF with CI=1' 'sueve gate: FAILED (arguments)' '' OFF 1
  pierzu_form 'OFF in the fast mode in CI' 'sueve gate: FAILED (arguments)' fast OFF true
  pierzu_form 'ON in CI' 'sueve gate: FAILED (arguments)' '' ON true
  pierzu_form 'none in CI' 'sueve gate: PASSED' '' '' true
}

# One working day: section 8 of CLAUDE.md. Each step must pass.
step() {
  shown=$*
  "$@" >"$base/out" 2>&1
  code=$?
  report "day: $shown" 0 $code
  [ $code = 0 ] || head -n 5 "$base/out"
}

working_day() {
  wanted day || return 0
  make_repository
  g worktree remove "$wt" && g branch -q -D work/a
  install_hooks
  touch "$base/gate_passes"
  cd "$main"
  step git worktree add "$wt" -b work/day main
  cd "$wt"
  for n in 1 2 3; do echo $n >"day $n.txt"; step git add . ; step git commit -m "[TEST] Day $n"; done
  echo more >>'day 3.txt'
  step git commit -a --amend --no-edit
  step git commit --allow-empty -m '[TEST] Empty'
  echo w >>f.txt
  step git stash
  step git stash pop
  step git restore f.txt
  step git switch -c work/side
  step git switch work/day
  step git branch -d work/side
  echo r >r.txt; git add .; step git commit -m r
  step git revert --no-edit HEAD
  step git rebase main
  cd "$main"
  step git worktree add ../w2 -b work/other main
  cd "$base/w2" && echo o >o.txt && git add . && step git commit -m other
  step run_gate "$base/w2"
  cd "$main"
  step git merge --ff-only work/other
  step git worktree remove ../w2
  cd "$wt"
  step git rebase main
  step run_gate "$wt"
  cd "$main"
  step git merge --ff-only work/day
  step git merge --ff-only work/day
  step git merge --ff-only HEAD~1
  step git merge HEAD~2
  step git merge --no-ff --no-edit work/other
  step git status
  step git tag t1
  step git init -q --bare ../remote.git
  step git -C ../remote.git fetch -q ../main main:main
  step git fetch ../remote.git main:refs/remotes/origin/main
  step git pack-refs --all
  step git gc -q
  step git reset --hard HEAD
  step git worktree remove "$wt"
  step git branch -d work/day work/other
  step git worktree prune
  step sh tools/hooks/sueve_hooks.sh check
  report 'day: main is clean' '' "$(git status --porcelain)"
  report 'day: fsck' 0 "$(git fsck >/dev/null 2>&1; echo $?)"
}

install_step() { # name, expected exit code, command
  output=$(eval "$3" 2>&1)
  report "install: $1" "$2" $?
}

installer() {
  wanted install || return 0
  make_repository
  cd "$main"
  h=.git/hooks
  script='sh tools/hooks/sueve_hooks.sh'
  rm -rf $h
  install_step 'check before' 1 "$script check"
  install_step 'install' 0 "$script install"
  install_step 'check' 0 "$script check"
  install_step 'check from a worktree' 0 "cd ../wt && sh tools/hooks/sueve_hooks.sh check"
  install_step 'install again' 0 "$script install"
  echo '#' >>$h/pre-commit
  install_step 'check of a changed hook' 1 "$script check"
  install_step 'install over an old sueve hook' 0 "$script install && $script check"
  echo 'echo foreign' >$h/commit-msg
  before=$(cat $h/* | cksum)
  install_step 'install over a foreign hook' 1 "$script install"
  report 'install: nothing was changed' "$before" "$(cat $h/* | cksum)"
  install_step 'uninstall keeps the foreign hook' 0 "$script uninstall"
  report 'install: only the foreign hook is left' 'commit-msg' "$(ls $h | grep -v sample)"
  rm $h/commit-msg
  echo '# edit' >>tools/hooks/pre-commit
  install_step 'install takes main and not the disk' 0 "$script install && ! grep -q '# edit' $h/pre-commit"
  git config core.hooksPath x
  install_step 'check with core.hooksPath' 1 "$script check"
  install_step 'install with core.hooksPath' 1 "$script install"
  git config core.hooksPath ''
  install_step 'check with an empty core.hooksPath' 1 "$script check"
  git config --unset core.hooksPath
  git checkout -q tools
  rm $h/reference-transaction
  install_step 'check of a missing hook' 1 "$script check"
  $script uninstall >/dev/null
  g rm -q --cached tools/hooks/commit-msg && g commit -q -m gone
  install_step 'a hook is not in main' 1 "$script install"
  report 'install: no file' '' "$(ls $h | grep -v sample)"
  make_repository
  git clone -q "$main" "$base/clone"
  report 'install: a clone has no hooks' '' "$(ls "$base/clone/.git/hooks" | grep -v sample)"
}

PATH=$PATH:$(dirname "$(cygpath -u "$("$(printenv 'ProgramFiles(x86)')/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -find 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' | tr -d '\r')")")
commit_forms
uncovered_forms
kill_forms
rules
main_forms
github_forms
documentation_forms
single_cases
accept_forms
needs_the_user_forms
record_forms
pierzu_forms
working_day
installer
printf 'hook tests: %d, failed: %d\n' $tests $failures
[ $tests -gt 0 ] && [ $failures -eq 0 ]
