import io
import json
import os
import re
import shlex
import subprocess
import tokenize
from bisect import bisect_left
from pathlib import Path


SHEBANG = re.compile(r"^#![ \t]*/[^\n#]+(?:\n|$)")
ENV_SPLIT_OPTION = re.compile(r"^-(?:[0iv]*S|-split-string=)")
SHELLS = {"sh", "bash", "dash", "ash", "ksh", "zsh", "fish", "tcsh", "csh"}
SHELL_STARTUP_FILES = {f"{shell}rc" for shell in SHELLS} | {
    "profile", "bash_profile", "bash_login", "bash_logout", "bash_aliases", "bash.bashrc",
    "zprofile", "zshenv", "zlogin", "zlogout", "login", "logout", "csh.cshrc", "csh.login",
    "csh.logout", "ksh.kshrc", "envrc",
}
FILE_SUFFIXES = {
    "cpp": {".c", ".cc", ".cpp", ".cxx", ".c++", ".h", ".hh", ".hpp", ".hxx", ".ipp", ".ino", ".pde"},
    "python": {".py", ".pyi"},
    "shell": {f".{shell}" for shell in SHELLS},
    "ini": {".ini"},
    "yaml": {".yml", ".yaml"},
    "json": {".json"},
    "prose": {".md", ".markdown"},
    "binary": {".png", ".jpg", ".jpeg", ".gif", ".webp", ".ico"},
}
FILE_NAMES = {
    "shell": SHELL_STARTUP_FILES | {f".{name}" for name in SHELL_STARTUP_FILES},
    "ignore": {".gitignore", ".ignore", ".dockerignore", ".npmignore", ".prettierignore"},
    "prose": {"LICENSE"},
}
INTERPRETERS = {
    "shell": re.compile("|".join(sorted(SHELLS))),
    "python": re.compile(r"python(?:\d+(?:\.\d+)*)?"),
}
EXEMPT_KINDS = {"prose", "binary"}
CONFIG_MARKERS = {"ini": r"[;#]", "yaml": "#", "shell": "#", "ignore": "#"}
DIRECTIVES = {
    "cpp": (
        r"//\s*NOLINT\([\w.-]+(?:,\s*[\w.-]+)*\)",
        r"//\s*clang-format (?:off|on)",
    ),
    "python": (
        r"#\s*noqa:\s*[A-Z]+\d+(?:,\s*[A-Z]+\d+)*",
        r"#\s*type:\s*ignore\[[\w-]+(?:,\s*[\w-]+)*\]",
    ),
    "shell": (r"#\s*shellcheck disable=SC\d{4}(?:,SC\d{4})*",),
}

CPP_LINE_SPLICE = re.compile(r"\\[ \t\v\f]*\n")
CPP_TOKEN = re.compile(
    r'\b(?:u8|[uUL])?R"(?P<tag>[^\s()\\]{0,16})\('
    r'|"(?:\\.|[^"\\\n])*"'
    r"|(?:\b\d|\.\d)(?:[eEpP][+-]|'?\w|\.)*"
    r"|'(?:\\.|[^'\\\n])*'"
    r"|(?P<comment>//[^\n]*|/\*.*?(?:\*/|\Z))",
    re.DOTALL,
)


def splice_cpp_lines(source):
    if not CPP_LINE_SPLICE.search(source):
        return source, range(len(source))
    lines = []
    physical_offsets = []
    start = 0
    for line in io.StringIO(source):
        kept = CPP_LINE_SPLICE.sub("", line)
        lines.append(kept)
        physical_offsets.extend(range(start, start + len(kept)))
        start += len(line)
    return "".join(lines), physical_offsets


def cpp_comments(source):
    logical, physical_offsets = splice_cpp_lines(source)
    position = 0
    while match := CPP_TOKEN.search(logical, position):
        position = match.end()
        if match["tag"] is not None:
            terminator = ')' + match["tag"] + '"'
            body_start = physical_offsets[position - 1] + 1
            end = source.find(terminator, body_start)
            if end == -1:
                line = source.count("\n", 0, body_start) + 1
                raise SyntaxError(f"unterminated raw string on line {line}")
            position = bisect_left(physical_offsets, end + len(terminator))
        elif match["comment"]:
            line = source.count("\n", 0, physical_offsets[match.start()]) + 1
            yield line, match["comment"]


def python_comments(source):
    for token in tokenize.generate_tokens(io.StringIO(source).readline):
        if token.type == tokenize.COMMENT:
            yield token.start[0], token.string


def config_comments(source, markers):
    for number, line in enumerate(source.splitlines(), 1):
        match = re.search(markers, line)
        if match:
            yield number, line[match.start():]


def language(path):
    for kind, names in FILE_NAMES.items():
        if path.name in names:
            return kind
    suffix = path.suffix.lower()
    for kind, suffixes in FILE_SUFFIXES.items():
        if suffix in suffixes:
            return kind
    return None


def script_language(source):
    if not source.startswith("#!"):
        return None
    command_line = source.partition("\n")[0][2:].replace(r"\_", " ")
    try:
        words = iter(shlex.split(command_line))
    except ValueError:
        return None
    for word in words:
        word = ENV_SPLIT_OPTION.sub("", word)
        if word in {"-u", "--unset", "-C", "--chdir", "-P", "--argv0"}:
            next(words, None)
            continue
        if not word or word.startswith("-") or "=" in word:
            continue
        command = Path(word).name
        if command == "env":
            continue
        for kind, pattern in INTERPRETERS.items():
            if pattern.fullmatch(command):
                return kind
        break
    return None


def reject_json_constant(value):
    raise ValueError(f"invalid JSON number: {value}")


def comments(kind, source):
    if kind == "cpp":
        yield from cpp_comments(source)
    elif kind == "python":
        yield from python_comments(source)
    elif kind == "json":
        try:
            json.loads(source, parse_constant=reject_json_constant)
        except json.JSONDecodeError as error:
            yield from list(cpp_comments(source)) or [(error.lineno, error.msg)]
    else:
        yield from config_comments(source, CONFIG_MARKERS[kind])


def findings(kind, source):
    for number, comment in comments(kind, source):
        if number == 1 and kind in {"python", "shell"} and SHEBANG.match(source):
            yield number, "shebang"
        elif any(re.fullmatch(pattern, comment.rstrip()) for pattern in DIRECTIVES.get(kind, ())):
            yield number, "directive"
        else:
            yield number, "invalid JSON" if kind == "json" else "forbidden comment"


def main():
    root = Path(__file__).resolve().parents[1]
    tracked = subprocess.check_output(["git", "ls-files", "-z"], cwd=root)
    failed = False
    for name in filter(None, os.fsdecode(tracked).split("\0")):
        path = Path(name)
        kind = language(path)
        if kind in EXEMPT_KINDS:
            continue
        try:
            source = (root / path).read_text(encoding="utf-8-sig", errors="strict" if kind else "replace")
            kind = kind or script_language(source)
            if kind is None:
                print(f"unclassified file type: {path}")
                failed = True
                continue
            for number, result in findings(kind, source):
                print(f"{path}:{number}: {result}")
                if result not in {"shebang", "directive"}:
                    failed = True
        except (OSError, ValueError, SyntaxError, tokenize.TokenError) as error:
            print(f"{path}: {error}")
            failed = True
    return int(failed)


if __name__ == "__main__":
    raise SystemExit(main())
