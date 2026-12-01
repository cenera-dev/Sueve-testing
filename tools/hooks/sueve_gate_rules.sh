# sueve gate hook: functions that the hooks share

refuse() {
  printf 'sueve hook: %s\n' "$@" >&2
  exit 1
}

first_lines() { printf '%s\n' "$1" | head -n 5; }

# The files that decide what the gate checks.
protected_files() {
  "$@" -- ':(top,icase)tools' ':(top,icase)cmake' ':(top,icase).claude' \
    ':(top,icase,glob)**/.clang-tidy' ':(top,icase,glob)**/.clang-format' \
    ':(top,icase,glob)**/.gitattributes' \
    ':(top,icase)test/bootstrap/expected_smoke_output.txt'
}

WEAK_LINE='NOLINT|pragma[[:space:]]+warning|diagnostic[[:space:]]+ignored'
WEAK_LINE="$WEAK_LINE"'|_CRT_SECURE_NO|[/-]wd[0-9]|-Wno-|[^[:alnum:]][/-]W[0-3]([^[:alnum:]]|$)'
WEAK_LINE="$WEAK_LINE"'|SKIP[[:space:]]*\('

# Prints what the user must accept between two commits or trees. Nothing: no reason.
changes_for_the_user() {
  files=$(protected_files git diff-tree -r --name-only --no-renames "$1" "$2") || return 1
  diff=$(git diff-tree -r -p -U0 --text --no-renames --no-color --no-ext-diff --no-textconv \
    --output-indicator-new='>' "$1" "$2" -- ':(top)' ':(top,exclude,icase)*.md') || return 1
  lines=$(printf '%s\n' "$diff" | LC_ALL=C grep -aE "^>.*($WEAK_LINE)")
  [ $? -le 1 ] || return 1
  [ -z "$files" ] || printf 'protected files:\n%s\n' "$(first_lines "$files")"
  [ -z "$lines" ] || printf 'lines that can weaken a check:\n%s\n' "$(first_lines "$lines")"
}

# git gives the commits of a merge to its hooks in the names of variables.
merged_commits() { env | sed -n 's/^GITHEAD_\([0-9a-f]\{40,64\}\)=.*/\1/p'; }
