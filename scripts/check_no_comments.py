import io
import json
import os
import re
import subprocess
import tokenize
from bisect import bisect_right
from itertools import accumulate
from pathlib import Path


CPP_SUFFIXES = {".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx", ".ipp", ".ino"}
SHELL_SUFFIXES = {".sh", ".bash", ".zsh"}
SHEBANG = re.compile(r"^#![ \t]*/[^\n#]+(?:\n|$)")
SHELLS = {"sh", "bash", "dash", "ash", "ksh", "zsh", "fish", "tcsh", "csh"}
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

CPP_TOKEN = re.compile(
    r'\b(?:u8|[uUL])?R"(?P<tag>[^\s()\\]{0,16})\(.*?\)(?P=tag)"'
    r'|"(?:\\.|[^"\\\n])*"'
    r"|\b\d[\w']*"
    r"|'(?:\\.|[^'\\\n])*'"
    r"|(?P<comment>//[^\n]*|/\*.*?(?:\*/|\Z))",
    re.DOTALL,
)


def cpp_comments(source):
    lines = [line.removesuffix("\\\n") for line in source.splitlines(keepends=True)]
    offsets = list(accumulate(map(len, lines)))
    for match in CPP_TOKEN.finditer("".join(lines)):
        if match["comment"]:
            yield bisect_right(offsets, match.start()) + 1, match["comment"]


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
    suffix = path.suffix.lower()
    if suffix in CPP_SUFFIXES:
        return "cpp"
    if suffix in {".py", ".pyi"}:
        return "python"
    if suffix in SHELL_SUFFIXES:
        return "shell"
    if suffix in {".ini", ".yaml", ".yml", ".json"}:
        return suffix[1:]
    if path.name.endswith("ignore"):
        return "ignore"
    return None


def script_language(source):
    if not source.startswith("#!"):
        return None
    for word in source.partition("\n")[0][2:].split():
        command = Path(word).name
        if command == "env" or word.startswith("-") or "=" in word:
            continue
        if command in SHELLS:
            return "shell"
        if re.fullmatch(r"python(?:\d+(?:\.\d+)*)?", command):
            return "python"
        break
    return None


def comments(kind, source):
    if kind == "cpp":
        yield from cpp_comments(source)
    elif kind == "python":
        yield from python_comments(source)
    elif kind == "json":
        try:
            json.loads(source)
        except json.JSONDecodeError as error:
            yield from list(cpp_comments(source)) or [(error.lineno, error.msg)]
    else:
        yield from config_comments(source, r"[;#]" if kind == "ini" else r"#")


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
    for name in os.fsdecode(tracked).rstrip("\0").split("\0"):
        path = Path(name)
        kind = language(path)
        try:
            source = (root / path).read_text(encoding="utf-8-sig", errors="strict" if kind else "replace")
            kind = kind or script_language(source)
            if not kind:
                continue
            for number, result in findings(kind, source):
                print(f"{path}:{number}: {result}")
                if result not in {"shebang", "directive"}:
                    failed = True
        except (OSError, UnicodeError, SyntaxError, tokenize.TokenError) as error:
            print(f"{path}: {error}")
            failed = True
    return int(failed)


if __name__ == "__main__":
    raise SystemExit(main())
