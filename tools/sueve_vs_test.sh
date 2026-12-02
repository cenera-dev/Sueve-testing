#!/bin/bash
# Tests the finder of Visual Studio on a machine with Visual Studio 2026, its
# C++ tools and its C++ Clang tools:
#   bash tools/sueve_vs_test.sh

helper=$(cd "$(dirname "$0")" && pwd)/sueve_vs.py
python=$(command -v python)
tests=0
failures=0
environment=()

expect() { # expected exit code, pattern of the output, arguments
  local code=$1 pattern=$2
  shift 2
  tests=$((tests + 1))
  output=$(env "${environment[@]}" "$python" -I "$helper" "$@" 2>&1)
  actual=$?
  if [ "$actual" = "$code" ] && [[ $output =~ $pattern ]]; then
    result='ok  '
  else
    result=FAIL
    failures=$((failures + 1))
  fi
  printf '%s | exit %s | %s | %s\n' "$result" "$actual" "$*" "${output%%$'\n'*}"
}

expect 0 '^18\.[0-9]+\.' version
expect 0 'cmake version (4\.([2-9]|[1-9][0-9])|[5-9]\.|[1-9][0-9]+\.)' cmake --version
expect 0 'ctest version' ctest --version
expect 0 'clang-format version' clang-format --version
expect 0 'LLVM version' clang-tidy --version
expect 1 'cmake -E is not permitted' cmake -E echo x
expect 1 '^Finds Visual Studio' ''
expect 1 '^Finds Visual Studio'
expect 1 '^Finds Visual Studio' git --version
expect 1 '^Finds Visual Studio' version extra

environment=("ProgramFiles(x86)=$(mktemp -u -d)")
expect 1 '^Visual Studio 2026 with the C\+\+ tools is not installed$' version
expect 1 '^clang-format is not in Visual Studio' clang-format --version
environment+=("PATH=$(mktemp -u -d)")
expect 1 '^CMake is not in Visual Studio 2026 and not on the PATH$' cmake --version

printf 'sueve_vs tests: %d, failed: %d\n' $tests $failures
[ $failures -eq 0 ]
