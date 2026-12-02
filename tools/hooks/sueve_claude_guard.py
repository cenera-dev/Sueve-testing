"""Claude Code runs this before each Bash and PowerShell call:

    python -I tools/hooks/sueve_claude_guard.py < call.json

It refuses the commands that switch off the hooks of the gate. Exit code 2
blocks the call. It stops a mistake and not an intention: it does not look
into scripts.
"""

import os
import sys

BLOCK = 2


def finish(code, message=""):
    try:
        sys.stderr.write(message)
        sys.stderr.flush()
    finally:
        os._exit(code)


# Python ends with 1 after an error, and that code alone does not block a call.
sys.excepthook = lambda kind, error, trace: finish(
    BLOCK, f"sueve guard: error: {kind.__name__}: {error}\n")


def mentions_protected_names(data):
    lowered = data.lower()
    return any(name in lowered for name in (b"git", b".claude", b"sueve_"))


def hooks_installed(project):
    return (not os.path.isdir(f"{project}/.git")
            or os.path.exists(f"{project}/.git/hooks/sueve_gate_rules.sh"))


CALL = sys.stdin.buffer.read()
# A clone without the installed hooks has nothing to protect.
if not (mentions_protected_names(CALL)
        and hooks_installed(os.environ.get("CLAUDE_PROJECT_DIR", "."))):
    finish(0)

# Most calls end above. These imports double the time of a call.
import json  # noqa: E402
import re  # noqa: E402

# Python's \s also matches \x1c to \x1f, which no shell takes as a blank.
SPACE = r"[^\S\x1c-\x1f]"
NOT_SPACE = r"[\S\x1c-\x1f]"

PREFIX = {"if", "then", "else", "elif", "do", "while", "until", "!", "export"}
WRAPPER = {"env", "command", "exec", "time", "nohup", "xargs", "sudo",
           "timeout", "nice"}
SHELL = {"sh", "bash", "eval", "powershell", "pwsh", "cmd", "iex",
         "invoke-expression"}
READER = {"echo", "printf", "cat", "grep", "egrep", "rg", "head", "tail", "wc",
          "ls", "diff"}
WRITER = {"rm", "mv", "ln", "chmod", "touch", "truncate", "tee", "unlink",
          "rmdir", "del", "erase", "rd", "ren", "remove-item", "ri",
          "move-item", "mi", "rename-item", "rni", "new-item", "ni",
          "set-content", "sc", "add-content", "ac", "out-file",
          "clear-content", "clc"}
COPIER = {"cp", "copy", "install", "copy-item", "cpi"}
GIT_VALUE = {"-C", "--git-dir", "--work-tree", "--namespace", "--exec-path"}

BASH_HERE_DOCUMENT = re.compile(
    rf"(?<!<)<<(?!<)-?{SPACE}*(['\"\\]?)(\w+)\1?([^\n]*)\n(?:.*?\n)??"
    rf"{SPACE}*\2(?=\n|\)|$)", re.S)
POWERSHELL_HERE_STRING = re.compile(r"@(['\"])\n.*?\n\1@", re.S)
SINGLE_QUOTED = re.compile(r"'([^']*)'")
COMMENT = re.compile(r"(?<![^\s;&|(])(?<![\x1c-\x1f])#[^\n]*")
REDIRECTION = re.compile(r"\d?&?>[>|]?(?!&)")
DUPLICATION = re.compile(r"\d?>&\d?")
SEPARATOR = re.compile(r"[\n;|&(){}`]")
BLANKS = re.compile(r"[ \t]+")
BASH_BACKQUOTES = re.compile(r"(?<!\\)`([^`]*)`")


def block(reason):
    finish(BLOCK, f"sueve guard: this call {reason}. Only the user does this. "
                  "Do not try another form: report it.\n")


def program(word):
    name = re.sub(r".*[/\\]", "", word, count=1, flags=re.S).lower()
    return re.sub(r"\.exe$", "", name, count=1)


def is_protected(path):
    path = path.replace("\\", "/").lower()
    return bool(
        re.search(r"(^|/)\.git/(.*/)?(hooks|refs|packed-refs|config"
                  r"|config\.worktree|sueve-gate[^/]*)(/|$)", path)
        or re.search(r"(^|/)\.git/?$", path)
        or re.search(r"(^|/)\.claude(/?|/settings(\.local)?\.json)$", path))


def check_write(*paths):
    for path in paths:
        if is_protected(path):
            block(f"writes to {path}")


def check_assignment(word):
    if re.search(r"^(?:\$env:)?(?:GIT_CONFIG(?:_\w+)?|SUEVE_USER_ACCEPTS)"
                 r"(?:=|$)", word, re.I):
        block("sets a variable of the gate or of the git configuration")


def check_copy(words):
    *sources, target = words
    target = re.sub(r"[/\\]+$", "", target, count=1)
    if not re.search(r"\.claude$", target):
        return check_write(target)
    check_write(*(f"{target}/" + re.sub(r".*[/\\]", "", source, count=1,
                                        flags=re.S) for source in sources))


def options(words):
    found = []
    words = list(words)
    while words and words[0] != "--":
        word = words.pop(0)
        if word.startswith("-"):
            found.append(word)
        if re.search(r"^(-[^-mFCctSu]*[mFCct]|--(message|file|author|date"
                     r"|trailer|template|fixup|squash))$", word):
            del words[:1]
    return found


def check_commit(words):
    for option in options(words):
        if re.search(r"^--no-veri", option) or re.search(
                r"^-[^-mFCctSu]*n", option):
            block("skips the hooks")


def check_config(words):
    if not re.search(r"hookspath|alias\..*--no-veri", " ".join(words), re.I):
        return
    names = [word for word in words if not word.startswith("-")]
    if names and re.search(r"^(get|set|unset|list)$", names[0]):
        names.pop(0)
    if len(names) > 1 or any(
            re.search(r"^(--unset|--add|--replace-all|unset|set)", word)
            for word in words):
        block("changes the folder of the hooks or makes an alias that skips "
              "them")


def check_git(words):
    words = list(words)
    while words and words[0].startswith("-"):
        option = words.pop(0)
        value = option
        if re.search(r"^(-c|--config-env)$", option):
            value = words.pop(0) if words else ""
        if re.search(r"core\.hookspath", value, re.I):
            block("changes the folder of the hooks")
        if re.search(r"alias\..*--no-veri", value, re.I):
            block("makes an alias that skips the hooks")
        if option in GIT_VALUE:
            del words[:1]
    command = words.pop(0) if words else ""
    if command == "commit":
        check_commit(words)
    if command == "config":
        check_config(words)
    if command == "merge" and any(re.search(r"^--no-veri(f|fy)?$", option)
                                  for option in options(words)):
        block("skips the hooks")
    if command == "symbolic-ref" and re.search(
            rf"^(?:-{NOT_SPACE}+ )*refs/heads/main\b", " ".join(words), re.I):
        block("makes main another name of a branch")


def inner_end(text, start):
    """The end of a balanced group "(...)" at start, or None."""
    if not text.startswith("(", start):
        return None
    depth = 0
    position = start
    while position < len(text):
        character = text[position]
        if character in "'\"":
            close = text.find(character, position + 1)
            if close < 0:
                return None
            position = close + 1
            continue
        if character == "\\":
            if position + 1 == len(text):
                return None
            position += 2
            continue
        position += 1
        depth += {"(": 1, ")": -1}.get(character, 0)
        if depth == 0:
            return position
    return None


class Guard:
    def __init__(self, powershell):
        self._powershell = powershell
        self._escape = "`" if powershell else "\\"

    def check_text(self, text):
        for words in self.simple_commands(self.without_here_documents(text)):
            self.check_command(words)

    # The text of a here-document is data.
    def without_here_documents(self, text):
        text = text.replace("\r", "")
        if self._powershell:
            return POWERSHELL_HERE_STRING.sub("''", text)
        return BASH_HERE_DOCUMENT.sub(r"\3", text)

    def quoted_end(self, text, start):
        """The end of a double-quoted string at start, or None."""
        if not text.startswith('"', start):
            return None
        position = start + 1
        while position < len(text):
            character = text[position]
            if character == '"':
                if self._powershell and text.startswith('""', position):
                    position += 2
                    continue
                return position + 1
            if character == self._escape:
                if position + 1 == len(text):
                    return None
                position += 2
            elif character == "`":
                close = text.find("`", position + 1)
                position = position + 1 if close < 0 else close + 1
            elif character == "$":
                position = inner_end(text, position + 1) or position + 1
            else:
                position += 1
        return None

    def substitutions(self, quoted):
        found = []
        position = quoted.find("$")
        while position >= 0:
            end = None
            if position == 0 or quoted[position - 1] != self._escape:
                end = inner_end(quoted, position + 1)
            if end:
                found.append(quoted[position + 1:end])
            position = quoted.find("$", end or position + 1)
        if not self._powershell:
            found += BASH_BACKQUOTES.findall(quoted)
        return found

    # Simple commands as lists of words, without the quotes. A redirection is
    # the word ">" and then its file.
    def simple_commands(self, text):
        commands = []
        words = []
        word = None
        position = 0

        def end_word():
            nonlocal word
            if word is not None:
                words.append(word)
            word = None

        def end_command():
            nonlocal words
            end_word()
            commands.append(words)
            words = []

        while position < len(text):
            escaped = text[position] == self._escape
            if escaped and text.startswith("\n", position + 1):
                position += 2
            elif escaped and position + 1 < len(text):
                word = (word or "") + text[position + 1]
                position += 2
            elif match := SINGLE_QUOTED.match(text, position):
                word = (word or "") + match[1]
                position = match.end()
            elif quoted_end := self.quoted_end(text, position):
                quoted = text[position + 1:quoted_end - 1]
                word = (word or "") + quoted
                for inner in self.substitutions(quoted):
                    self.check_text(inner)
                position = quoted_end
            elif match := COMMENT.match(text, position):
                position = match.end()
            elif match := REDIRECTION.match(text, position):
                end_word()
                words.append(">")
                position = match.end()
            elif match := DUPLICATION.match(text, position):
                end_word()
                position = match.end()
            elif SEPARATOR.match(text, position):
                end_command()
                position += 1
            elif match := BLANKS.match(text, position):
                end_word()
                position = match.end()
            else:
                word = (word or "") + text[position]
                position += 1
        end_command()
        return [command for command in commands if command]

    def check_command(self, words):
        for index, word in enumerate(words[:-1]):
            if word == ">":
                check_write(words[index + 1])
        words = list(words)
        name = ""
        while words:
            word = words.pop(0)
            check_assignment(word)
            if self._powershell and (
                    variable := re.match(r"\$[\w:]+(=|$)", word)):
                word = word[variable.end():]
                if words and re.search(r"^\+?=$", words[0]):
                    words.pop(0)
                if word:
                    words.insert(0, word)
                continue
            name = program(word)
            if not (name in PREFIX or re.search(r"^\w+=", word)
                    or word.startswith("-")):
                break
        if name in WRAPPER or name in SHELL:
            return self.check_each_start(name, words)
        if name == "git":
            return check_git(words)
        if name == "sueve_hooks.sh" and any(
                re.search(r"^(un)?install$", word) for word in words):
            block("installs or removes the hooks")
        if name in WRITER or (re.search(r"^(sed|perl)$", name) and any(
                re.search(r"^-\w*i", word) for word in words)):
            check_write(*words)
        if name in COPIER and len(words) > 1:
            check_copy(words)
        if name == "dd":
            check_write(*(match[1] for word in words
                          if (match := re.search(r"^of=(.*)", word))))

    # The options of these programs differ too much to know which word is the
    # command, so each word can be its start, or a complete script.
    def check_each_start(self, wrapper, words):
        for index, word in enumerate(words):
            if program(word) in READER:
                return
            if wrapper in SHELL and re.search(SPACE, word):
                self.check_text(word)
            if not word.startswith("-"):
                self.check_command(words[index:])
            if program(word) == "git":
                return


def reject_constant(name):
    raise ValueError(f"{name} is not JSON")


def read_call(data):
    call = json.loads(data.decode("utf-8"), parse_constant=reject_constant)
    # A lone surrogate is not valid UTF-8: this raises an error for it.
    json.dumps(call, ensure_ascii=False).encode("utf-8")
    if not isinstance(call, dict):
        raise TypeError("the call is not a JSON object")
    tool_input = call.get("tool_input")
    if not isinstance(tool_input, (dict, type(None))):
        raise TypeError("tool_input is not a JSON object")
    command = (tool_input or {}).get("command")
    return call.get("tool_name") == "PowerShell", command


POWERSHELL, COMMAND = read_call(CALL)
if isinstance(COMMAND, str):
    Guard(POWERSHELL).check_text(COMMAND)
finish(0)
