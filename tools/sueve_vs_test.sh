#!/bin/bash
# Tests the finder of Visual Studio on a machine with Visual Studio 2026:
#   bash tools/sueve_vs_test.sh

helper=$(cd "$(dirname "$0")" && pwd)/sueve_vs.py
tests=0
failures=0

expect() { # expected exit code, pattern of the output, arguments
  local code=$1 pattern=$2
  shift 2
  tests=$((tests + 1))
  output=$(python -I "$helper" "$@" 2>&1)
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
expect 0 'cmake version [4-9]\.' cmake --version
expect 0 'ctest version' ctest --version
expect 0 'clang-format version' clang-format --version
expect 0 'LLVM version' clang-tidy --version
expect 1 'cmake -E is not permitted' cmake -E echo x
expect 1 '^Finds Visual Studio' ''
expect 1 '^Finds Visual Studio'
expect 1 '^Finds Visual Studio' git --version
expect 1 '^Finds Visual Studio' version extra

no_vswhere() { env "ProgramFiles(x86)=$(mktemp -u -d)" "$@"; }
tests=$((tests + 2))
no_vswhere python -I "$helper" version > /dev/null 2>&1 && { echo 'FAIL | version without vswhere'; failures=$((failures + 1)); }
no_vswhere python -I "$helper" clang-format --version > /dev/null 2>&1 && { echo 'FAIL | clang-format without vswhere'; failures=$((failures + 1)); }

printf 'sueve_vs tests: %d, failed: %d\n' $tests $failures
[ $failures -eq 0 ]
