#!/bin/sh
# The user runs this in Git Bash:
#   sh tools/hooks/sueve_hooks.sh install
#   sh tools/hooks/sueve_hooks.sh check
#   sh tools/hooks/sueve_hooks.sh uninstall
#
# The source is the commit of main, and not the files on disk.

HOOKS='sueve_gate_rules.sh pre-commit pre-merge-commit commit-msg reference-transaction'
MARK='# sueve gate hook'

fail() { printf '%s\n' "$@" >&2; exit 1; }

is_ours() { grep -q "^$MARK" "$folder/$1"; }
committed() { git cat-file blob "refs/heads/main:tools/hooks/$1"; }
is_committed() { committed "$1" | cmp -s - "$folder/$1"; }

require_no_foreign_hook() {
  for hook in $HOOKS; do
    committed "$hook" >/dev/null 2>&1 || fail "main has no tools/hooks/$hook: nothing was changed"
    [ ! -e "$folder/$hook" ] || is_ours "$hook" ||
      fail "$folder/$hook is not a sueve hook: nothing was changed"
  done
}

require_default_folder() {
  git config --get core.hooksPath >/dev/null
  [ $? -eq 1 ] ||
    fail "core.hooksPath is set: git does not use $folder" "$(git config --show-origin --get-all core.hooksPath)"
}

install_hook() {
  committed "$1" >"$folder/$1.new" && chmod +x "$folder/$1.new" && mv -f "$folder/$1.new" "$folder/$1" ||
    fail "cannot write $folder/$1: the hooks are not complete"
  printf 'installed %s\n' "$folder/$1"
}

install_all() {
  require_default_folder
  mkdir -p "$folder" || fail "cannot make $folder"
  require_no_foreign_hook
  for hook in $HOOKS; do install_hook "$hook"; done
}

check_all() {
  require_default_folder
  for hook in $HOOKS; do
    is_committed "$hook" || fail "$folder/$hook is not the file of main"
  done
  printf 'the hooks in %s are the hooks of main\n' "$folder"
}

uninstall_all() {
  for hook in $HOOKS; do
    [ -e "$folder/$hook" ] || continue
    if is_ours "$hook"; then
      rm -f "$folder/$hook" && printf 'removed %s\n' "$folder/$hook" || fail "cannot remove $folder/$hook"
    else
      printf 'kept %s: it is not a sueve hook\n' "$folder/$hook"
    fi
  done
}

folder=$(git rev-parse --path-format=absolute --git-common-dir)/hooks || fail 'not in a git worktree'
case $1 in
  install) install_all ;;
  check) check_all ;;
  uninstall) uninstall_all ;;
  *) fail 'usage: sh tools/hooks/sueve_hooks.sh install|check|uninstall' ;;
esac
