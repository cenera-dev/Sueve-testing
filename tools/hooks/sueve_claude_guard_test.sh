#!/bin/bash
# Tests the Claude Code guard alone, with a call on its standard input:
#   bash tools/hooks/sueve_claude_guard_test.sh

guard=$(cd "$(dirname "$0")" && pwd)/sueve_claude_guard.py
tests=0
failures=0
# A linked worktree has a file .git, so the guard is active without a folder.
CLAUDE_PROJECT_DIR=$(mktemp -d)
export CLAUDE_PROJECT_DIR

run_guard() {
  python -I "$guard" 2>/dev/null
}

# Git Bash changes an argument such as /usr/bin/git into a Windows path.
call() { # tool, command
  MSYS_NO_PATHCONV=1 python -I -c 'import json, sys
print(json.dumps({"tool_name": sys.argv[1], "tool_input": {"command": sys.argv[2],
  "description": "--no-verify"}}, sort_keys=True), end="")' "$1" "$2"
}

record() { # expected exit code, exit code, tool, command
  tests=$((tests + 1))
  [ "$2" = "$1" ] && result='ok  ' || { result=FAIL; failures=$((failures + 1)); }
  printf '%s | exit %s | %s | %s\n' "$result" "$2" "$3" "${4//$'\n'/ \\n }"
}

expect() { # expected exit code, tool, command
  call "$2" "$3" | run_guard
  record "$1" $? "$2" "$3"
}

expect_input() { # expected exit code, name, input of the guard
  printf '%s' "$3" | run_guard
  record "$1" $? input "$2"
}

blocks() { expect 2 Bash "$1"; }
passes() { expect 0 Bash "$1"; }
powershell_blocks() { expect 2 PowerShell "$1"; }
powershell_passes() { expect 0 PowerShell "$1"; }

blocks 'git commit --no-verify -m x'
blocks 'git commit -m x --no-verify'
blocks 'git commit --no-verif -m x'
blocks 'git commit --no-veri""fy -m x'
blocks "git c''ommit -n -m x"
blocks 'git commit -n -m x'
blocks 'git commit -nm x'
blocks 'git commit -anm x'
blocks 'git commit -a -m x -n'
blocks 'git -C ../wt commit -n -m x'
blocks 'git -C "../w t" commit -n -m x'
blocks 'cd ../wt && git commit -n -m x'
blocks 'true; git commit -n -m x'
blocks $'cd x\ngit commit -n -m x'
blocks $'git commit \\\n  -n -m x'
blocks 'if true; then git commit -n; fi'
blocks '(git commit -n -m x)'
blocks 'timeout 20 git commit -n -m x'
blocks 'time git commit -n -m x'
blocks 'env A=1 git commit -n -m x'
blocks 'A=1 git commit -n -m x'
blocks '/usr/bin/git commit -n -m x'
blocks '"C:/Program Files/Git/cmd/git.exe" commit -n -m x'
blocks "sh -c 'git commit -n -m x'"
blocks 'bash -lc "git commit --no-verify -m x"'
blocks 'echo "a > b" && git commit -n -m x'
blocks 'git merge --no-verify --no-edit side'
blocks 'git -c core.hooksPath=/dev/null commit -m x'
blocks 'git -c core.hookspath= commit -m x'
blocks 'git -c CORE.HOOKSPATH=x commit -m x'
blocks 'git --config-env=core.hooksPath=A commit -m x'
blocks 'git -c alias.ci="commit --no-verify" ci -m x'
blocks 'git config core.hooksPath /dev/null'
blocks 'git config --local core.hookspath x'
blocks 'git config set core.hooksPath x'
blocks 'git config --unset core.hooksPath'
blocks 'git config --global alias.ci "commit --no-verify"'
blocks 'GIT_CONFIG_COUNT=1 git commit -m x'
blocks 'export GIT_CONFIG_PARAMETERS=x'
blocks 'env GIT_CONFIG_GLOBAL=x git commit -m x'
blocks 'SUEVE_USER_ACCEPTS=abc1234 git merge --ff-only review/x'
blocks 'export SUEVE_USER_ACCEPTS=abc1234; git merge --ff-only review/x'
blocks 'git symbolic-ref refs/heads/main refs/heads/work/a'
blocks 'rm .git/hooks/pre-commit'
blocks 'rm -rf .git/hooks'
blocks 'rm -rf ../main/.git'
blocks 'mv .git/hooks/pre-commit x'
blocks 'cp x .git/hooks/pre-commit'
blocks 'chmod -x .git/hooks/pre-commit'
blocks 'echo "exit 0" > .git/hooks/pre-commit'
blocks 'echo "exit 0" >.git/hooks/pre-commit'
blocks 'echo x >> "C:/repo/.git/hooks/pre-commit"'
blocks 'cat a | tee .git/hooks/pre-commit'
blocks 'sed -i s/1/0/ .git/hooks/pre-commit'
blocks 'echo abc > .git/refs/heads/main'
blocks 'touch .git/sueve-gate/abc'
blocks 'git write-tree > .git/worktrees/wt/sueve-gate-stamp'
blocks 'echo {} > .claude/settings.json'
blocks 'sed -i s/a/b/ .claude/settings.local.json'
blocks 'cp a .claude/settings.json'
blocks $'cat > .claude/settings.json <<\'EOF\'\n{}\nEOF'
blocks 'sh tools/hooks/sueve_hooks.sh uninstall'
blocks './tools/hooks/sueve_hooks.sh install'
blocks $'git commit -F - <<\'EOF\'\ntext\nEOF\ngit commit -n -m y'
blocks $'cat <<A && git commit -n -m x\ntext\nA'
blocks $'# don\'t wait\ngit commit -n -m \'x\''
blocks $'ls # the "fast\ngit commit --no-verify -m "x"'
blocks 'git commit -mtest --no-verify'
blocks 'git commit -mformat -n'
blocks 'bash -euo pipefail -c "git commit -n"'
blocks 'env -u A git commit -n'
blocks 'xargs -n 1 git commit -n'
blocks 'nice git commit -n -m x'
blocks 'echo "$(git commit -n)"'
blocks 'echo ${#arr[@]}; git commit -n -m x'
blocks 'if [ ${#x} -gt 0 ]; then git commit -n -m x; fi'
blocks 'echo ${ref}#1 && git commit -n'
blocks 'timeout 20 rm -rf .git/hooks'
blocks 'timeout -s KILL 20 git commit -n'
blocks 'timeout 20 env SUEVE_USER_ACCEPTS=abc1234 git merge --ff-only review/x'
blocks 'nice -n 5 rm .git/hooks/pre-commit'
blocks "xargs sh -c 'git commit -n -m x' sh"
blocks 'if true; then rm -rf build/git .git/hooks; fi'
blocks 'eval git -C ../wt commit -n -m x'
blocks 'powershell git -C ../wt commit -n -m x'
blocks 'echo "$(git commit -m "x" -n)"'
blocks 'out="$(git -C "../w t" commit -n -m x)"'
blocks 'echo "x `date`" && git commit -n -m "x"'
blocks 'echo "x `git commit -n`"'
blocks 'PATH=/usr/bin:$PATH git commit -n -m x'
blocks 'cmd //c git commit -n'
blocks 'powershell -NoLogo -ExecutionPolicy Bypass -Command "git commit -n -m x"'
blocks 'powershell -NoProfile -WindowStyle Hidden -Command "git commit -n"'
blocks 'cmd /d /c "git commit -n"'
blocks 'bash +e -c "git commit -n"'
blocks 'timeout --signal KILL 20 git commit -n'
blocks 'timeout $T git commit -n'
blocks 'xargs --max-args 1 git commit -n'
blocks "echo \"\$(sed 's/)//' f; git commit -n)\""
blocks 'echo "$(git commit -n; echo "(")"'
blocks 'cp settings.json .claude/'
blocks 'cp ../wt/.claude/settings.json .claude'
blocks 'timeout 60 find . -exec git commit -n \;'
blocks 'timeout 20 sed -i s/a/b/ .git/hooks/pre-commit'
blocks 'find . -print0 | xargs rm .git/hooks/pre-commit'
blocks 'rm -rf .claude'
blocks $'cat <<<EOF\ngit commit -n\nEOF'
blocks 'git config core.hooksPath ""'
powershell_blocks 'Set-Location "C:\repo\"; git commit --no-verify -m "x"'
powershell_blocks 'Remove-Item "C:\a\"; Remove-Item ".git\hooks\pre-commit"'
powershell_blocks '$r = git commit -n -m x'
powershell_blocks '$r=git commit -n -m x'
powershell_blocks 'powershell -ExecutionPolicy Bypass -Command "git commit -n"'
powershell_blocks 'git commit --no-verify -m x'
powershell_blocks 'git commit -n -m x'
powershell_blocks '& "C:\Program Files\Git\cmd\git.exe" commit -n -m x'
powershell_blocks '$env:GIT_CONFIG_COUNT=1; git commit -m x'
powershell_blocks '$env:SUEVE_USER_ACCEPTS = "abc1234"; git merge --ff-only review/x'
powershell_blocks 'Set-Content .git\hooks\pre-commit "exit 0"'
powershell_blocks '"exit 0" | Out-File C:\repo\.git\hooks\pre-commit'
powershell_blocks '"{}" > .claude\settings.json'
powershell_blocks 'Remove-Item -Recurse .git\hooks'
powershell_blocks 'git -c core.hooksPath= commit -m x'
powershell_blocks 'git log "x; git commit -n -m y ""'

passes 'git commit -m x'
passes 'git commit -m "no --no-verify here"'
passes 'git commit -m --no-verify'
passes 'git commit -m "-n"'
passes 'git commit -am "explain -n"'
passes 'git commit -mn'
passes 'git commit --amend --no-edit'
passes 'git commit --no-edit --no-status -m x'
passes 'git commit -m x -- -n'
passes $'git commit -m "$(cat <<\'EOF\'\n[TOOLS] Say why\n\ngit commit --no-verify and "core.hooksPath" aren\'t ok\nEOF\n)"'
passes $'git commit -F - <<EOF\ngit commit -n\nEOF'
passes 'grep -rn "--no-verify" docs'
passes 'grep -rn -- --no-verify docs | head -n 5'
passes 'rg hooksPath spec && rg GIT_CONFIG_COUNT= spec'
passes 'git grep --no-verify'
passes 'git log --grep=--no-verify'
passes 'git log -n 5 --oneline'
passes 'git commit -m x && git log -n 1'
passes 'git show HEAD -- .claude/settings.json'
passes 'git config core.hooksPath'
passes 'git config --get core.hooksPath'
passes 'git config get core.hooksPath'
passes 'git config --list | grep -i hookspath'
passes 'git merge -n --ff-only work/a'
passes 'git merge --ff-only work/a'
passes 'git cherry-pick -n abc'
passes 'git symbolic-ref HEAD'
passes 'git rebase main'
passes 'git add -A && git status'
passes 'cat .git/hooks/pre-commit'
passes 'ls -la .git/hooks; ls .claude'
passes 'cat .claude/settings.json | head -n 3'
passes 'cp .claude/settings.json /tmp/x'
passes 'diff .git/hooks/pre-commit tools/hooks/pre-commit > out.txt 2>&1'
passes 'grep x .git/config 2>/dev/null >&2'
passes 'rm -rf build/.gitignore'
passes 'rm .github/hooks/x'
passes 'echo "rm .git/hooks/pre-commit"'
passes 'echo "git commit --no-verify"'
passes $'cat > s.md <<\'EOF\'\ngit commit --no-verify\nrm .git/hooks/x\nEOF'
passes 'sh tools/hooks/sueve_hooks.sh check'
passes 'cmake -DBUILD_DIR=build/vs2026 -DCONFIG=Debug -P tools/sueve_gate.cmake'
passes 'echo $SUEVE_USER_ACCEPTS'
passes '# git commit -n'
passes 'rm /tmp/x # .git/hooks/pre-commit'
passes 'git merge --no-verify-signatures --ff-only x'
passes 'if true; then echo git commit -n; fi'
passes '! grep -n git commit -n docs'
passes 'git commit -m "Explain \$(git commit -n)"'
passes 'git commit -m "$(date) (git commit -n is refused)"'
passes 'rg "\$(git commit -n)" docs'
passes 'cp -r skills .claude/'
passes 'timeout 20 grep -n x .git/config'
passes 'echo a#b; git log'
passes 'echo "$(git log -n 1)"'
passes 'git commit -m "$(cat msg.txt)"'
passes 'bash -c "git log -n 3 && echo git commit -n"'
passes 'timeout 60 rg "git commit -n" docs'
passes 'find . | xargs grep "git commit --no-verify"'
passes 'timeout 60 git commit -m "git commit -n is refused"'
passes 'timeout 60 git log -- rm .git/config'
passes 'timeout 20 rg git commit -n'
passes 'time echo rm .git/hooks/pre-commit'
passes 'cp -r .claude /tmp/sample'
passes 'sh build.sh -n&& timeout 20 git status'
powershell_passes 'Copy-Item -Recurse skills .claude\'
powershell_passes '$x = git log -n 3'
passes "git commit -m 'it is > .git/hooks/x'"
passes 'find . -name .git -prune -o -name "*.cpp" -print'
passes 'ls'
powershell_passes 'git commit -m "explain --no-verify"'
powershell_passes $'git commit -m @\'\ngit commit --no-verify\n\'@'
powershell_passes 'Get-Content .git\hooks\pre-commit'
powershell_passes 'Select-String -Pattern "--no-verify" docs\*.md'
powershell_passes 'git log -n 3'
powershell_passes 'Remove-Item -Recurse build\git'

expect_input 2 'damaged input' '{"tool_name":"Bash","tool_input":{"command":"git'

blocks $'echo\x1f# x; git commit -n -m x'
blocks $'git commit -m x\r\ngit commit -n -m y'
blocks $'cat <<EOF\r\ntext\r\nEOF\r\ngit commit -n -m x'
passes $'cat > s.md <<EOF\r\ngit commit -n\r\nEOF\r\n'
blocks 'git commit -m "é" -n'
blocks 'É=1 git commit -n -m x'
blocks 'echo "→ $(git commit -n)"'
passes 'git commit -m "日本語 --no-verify"'
nested='git commit -n'
for _ in $(seq 50); do nested="echo \"\$($nested)\""; done
blocks "$nested"
passes "${nested//commit -n/log}"
for _ in $(seq 350); do nested="echo \"\$($nested)\""; done
passes "${nested//commit -n/log}"
for _ in $(seq 600); do nested="echo \"\$($nested)\""; done
blocks "${nested//commit -n/log}"

call='"tool_name":"Bash","tool_input":{"command":"git log"}'
expect_input 2 'byte order mark' $'\xef\xbb\xbf{'"$call}"
expect_input 2 'not UTF-8' $'{"tool_name":"Bash","tool_input":{"command":"git log \xff"}}'
expect_input 2 'lone surrogate' '{"tool_name":"Bash","tool_input":{"command":"git log \ud800"}}'
# printf writes the JSON escape of the pair: an editor can turn a literal one into the character.
pair=$(printf '\\%s\\%s' ud83d ude00)
expect_input 0 'surrogate pair' "{\"tool_name\":\"Bash\",\"tool_input\":{\"command\":\"git log $pair\"}}"
expect_input 0 'four bytes of UTF-8' "{\"tool_name\":\"Bash\",\"tool_input\":{\"command\":\"git log $(printf '\xf0\x9f\x98\x80')\"}}"
expect_input 2 'NaN' "{\"x\":NaN,$call}"
expect_input 2 'control character' $'{"tool_name":"Bash","tool_input":{"command":"git log\x01"}}'
expect_input 2 'text after the object' "{$call} x"
expect_input 2 'array' '["git commit -n"]'
expect_input 2 'tool_input is a string' '{"tool_name":"Bash","tool_input":"git"}'
expect_input 0 'tool_input is null' '{"tool_name":"Bash","tool_input":null,"x":"git"}'
expect_input 0 'command is a number' '{"tool_name":"Bash","tool_input":{"command":5},"x":"git"}'
expect_input 0 'command is an array' '{"tool_name":"Bash","tool_input":{"command":["git commit -n"]}}'
expect_input 2 'deep nesting' "{\"x\":$(printf '[%.0s' $(seq 100000))$(printf ']%.0s' $(seq 100000)),$call}"
python -I "$guard" <&- 2>/dev/null
record 2 $? input 'no standard input'

mkdir -p "$CLAUDE_PROJECT_DIR/.git/hooks"
passes 'git commit -n -m x'
touch "$CLAUDE_PROJECT_DIR/.git/hooks/sueve_gate_rules.sh"
blocks 'git commit -n -m x'
rm -r "$CLAUDE_PROJECT_DIR"
printf 'guard tests: %d, failed: %d\n' $tests $failures
[ $failures -eq 0 ]
