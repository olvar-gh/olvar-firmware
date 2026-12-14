import io
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest.mock import patch

from scripts.check_no_comments import findings, language, main


class CommentChecks(unittest.TestCase):
    def scan(self, name, source):
        return list(findings(language(Path(name)), source))

    def check_tracked(self, name, source):
        output = io.StringIO()
        with (
            patch("subprocess.check_output", return_value=name.encode() + b"\0"),
            patch.object(Path, "read_text", return_value=source),
            redirect_stdout(output),
        ):
            status = main()
        return status, output.getvalue().splitlines()

    def test_tracked_platformio_sources_and_headers(self):
        for suffix in (".c", ".cc", ".cpp", ".cxx", ".c++", ".h", ".hpp", ".ino", ".pde"):
            with self.subTest(suffix=suffix):
                path = f"src/demo{suffix}"
                self.assertEqual(self.check_tracked(path, "int x; // note\n"),
                                 (1, [f"{path}:1: forbidden comment"]))

    def test_unknown_tracked_types_fail_even_without_comments(self):
        for path in ("extra.unclassified", "config.toml", "include/x.h++", "tools/run", "fooignore"):
            with self.subTest(path=path):
                self.assertEqual(self.check_tracked(path, "value = 1\n"),
                                 (1, [f"unclassified file type: {path}"]))

    def test_only_recognized_interpreters_classify_scripts(self):
        self.assertEqual(self.check_tracked("tools/run", "#!/usr/bin/env ruby\n# note\n"),
                         (1, ["unclassified file type: tools/run"]))

    def test_exempt_prose_and_images(self):
        for path in ("README.md", "docs/guide.markdown", "LICENSE", "docs/board.png"):
            with self.subTest(path=path):
                self.assertEqual(self.check_tracked(path, "# Title\n// example"), (0, []))

    def test_tracked_json_requires_valid_json(self):
        path = "docs/contract/data.json"
        self.assertEqual(self.check_tracked(path, '{"text": "//"}'), (0, []))
        for value in ("// note\n{}", "NaN", "Infinity", "-Infinity", '{"x": 2,}'):
            with self.subTest(value=value):
                self.assertEqual(self.check_tracked(path, value)[0], 1)

    def test_cpp_literals_and_preprocessor(self):
        source = r'''#pragma once
#include <cstdint>
auto url = "http://localhost/\"/*";
auto quote = '\'';
auto slash = '/';
auto raw = u8R"tag(" // not a comment
/* neither */ )tag";
auto value = 1'000;
'''
        self.assertEqual(self.scan("pins.hpp", source), [])

    def test_raw_prefix_must_start_a_token(self):
        source = '#define SENSOR "SHT31"\nconst char *name = SENSOR"(" /* note */ ")";'
        self.assertEqual(self.scan("sensor.cpp", source), [(2, "forbidden comment")])
        for prefix in ("R", "u8R", "uR", "UR", "LR"):
            with self.subTest(prefix=prefix):
                literal = f'auto value = {prefix}"x(" /* data */ // )x";'
                self.assertEqual(self.scan("sensor.cpp", literal), [])

    def test_digit_separators_do_not_hide_trailing_comments(self):
        for number in ("0x1.a'bp0", "0x.F'Fp-2", "0X1.2'A'Fp+1", "1.2'3e-1'0", ".1'2", "1'000"):
            with self.subTest(number=number):
                source = f"constexpr double gain = {number}; // sensor's gain"
                self.assertEqual(self.check_tracked("sensor.cpp", source),
                                 (1, ["sensor.cpp:1: forbidden comment"]))
                source = f"auto n = {number}; /* note */ auto c = '/';"
                self.assertEqual(self.scan("sensor.cpp", source), [(1, "forbidden comment")])

    def test_c_and_cpp_report_each_comment_at_its_start(self):
        source = 'int n; /* a\n b */ /** c */\n"//" // d\n/\\\n/ e'
        for name in ("x.c", "x.h", "x.cpp"):
            with self.subTest(name=name):
                self.assertEqual(self.scan(name, source), [
                    (1, "forbidden comment"), (2, "forbidden comment"),
                    (3, "forbidden comment"), (4, "forbidden comment"),
                ])

    def test_backslash_newline_is_literal_inside_raw_strings(self):
        start = 'auto s = R"(x)\\\n'
        for ending in (
            '")"; // "note"',
            '" \' )"; // it\'s hidden',
            '" \' )"; /* note */ auto c = \'x\';',
        ):
            with self.subTest(ending=ending):
                self.assertEqual(self.check_tracked("demo.cpp", start + ending),
                                 (1, ["demo.cpp:2: forbidden comment"]))
        self.assertEqual(self.check_tracked("demo.cpp", start + '" // data)";'), (0, []))

    def test_splicing_resumes_after_a_tagged_raw_string(self):
        source = 'auto s = u8R\\\n"tag(x)tag\\\n" // data)tag"; /\\\n* note */\n// more'
        self.assertEqual(self.scan("demo.cpp", source), [
            (3, "forbidden comment"), (5, "forbidden comment"),
        ])

    def test_gnu_splice_with_trailing_whitespace(self):
        self.assertEqual(self.scan("demo.cpp", "int x; /\\  \n/ note"), [(1, "forbidden comment")])

    def test_python_uses_token_boundaries(self):
        source = 'value = """# one\n# two""" # three\n# four'
        self.assertEqual(self.scan("check.py", source), [
            (2, "forbidden comment"), (3, "forbidden comment"),
        ])

    def test_configuration_rejects_leading_and_trailing_comments(self):
        for name in ("project.ini", "ci.yml", "test.yaml", "run.sh", ".gitignore"):
            with self.subTest(name=name):
                self.assertEqual(self.scan(name, "  # a\nvalue # b"), [
                    (1, "forbidden comment"), (2, "forbidden comment"),
                ])
        self.assertEqual(self.scan("local.ini", "; a\nkey=v ; b"), [
            (1, "forbidden comment"), (2, "forbidden comment"),
        ])

    def test_json(self):
        self.assertEqual(self.scan("file.json", '{"url":"https://example.org/#x"}'), [])
        self.assertEqual(self.scan("file.json", '{\n// a\n/* b */}'), [
            (2, "invalid JSON"), (3, "invalid JSON"),
        ])

    def test_shebang_only_at_start_of_script(self):
        line = "#!/usr/bin/env bash"
        self.assertEqual(self.scan("run.sh", line), [(1, "shebang")])
        self.assertEqual(self.scan("run.sh", "\n" + line), [(2, "forbidden comment")])
        self.assertEqual(self.scan("ci.yml", line), [(1, "forbidden comment")])

    def test_tracked_scripts_without_recognized_extensions(self):
        for name, line in (
            ("tools/publish", "#!/usr/bin/env bash"),
            ("scripts/build", "#!/usr/bin/env python3"),
            ("tools/check.local", "#!/bin/sh -e"),
            ("scripts/prepare", "#!/usr/local/bin/python3.12"),
            ("scripts/run", "#!/usr/bin/env -S python3 -u"),
        ):
            with self.subTest(name=name):
                source = line + "\n# note\n"
                self.assertEqual(self.check_tracked(name, source), (1, [
                    f"{name}:1: shebang", f"{name}:2: forbidden comment",
                ]))

    def test_env_with_attached_split_string(self):
        for args in (
            "-Sbash -eu", "-S/bin/sh -e", '-S"bash" -eu', "--split-string=bash -eu",
            r"-Sbash\_-eu", "-S-u APP bash -eu", "-iSbash -eu",
        ):
            with self.subTest(args=args):
                source = f"#!/usr/bin/env {args}\n# note\necho ok\n"
                self.assertEqual(self.check_tracked("tools/run", source), (1, [
                    "tools/run:1: shebang", "tools/run:2: forbidden comment",
                ]))
        source = '#!/usr/bin/env -Spython3 -u\nprint("#")\n# note\n'
        self.assertEqual(self.check_tracked("scripts/run", source), (1, [
            "scripts/run:1: shebang", "scripts/run:3: forbidden comment",
        ]))

    def test_sourced_shell_files_need_no_shebang(self):
        for name in (
            ".bashrc", ".bash_profile", ".bash_login", ".bash_logout", ".profile", ".kshrc",
            ".zshrc", ".zprofile", ".zshenv", ".zlogin", ".zlogout", ".cshrc", ".tcshrc",
            ".login", ".logout", ".bash_aliases", "bash.bashrc", "profile", "zshrc", "csh.login",
            ".shrc", ".dashrc", ".ashrc", ".envrc", "setup.sh", "setup.bash", "setup.dash",
            "setup.ash", "setup.ksh", "setup.zsh", "config.fish", "setup.tcsh", "setup.csh",
        ):
            with self.subTest(name=name):
                path = f"tools/{name}"
                self.assertEqual(self.check_tracked(path, "# setup note\nexport APP=olvar\n"),
                                 (1, [f"{path}:1: forbidden comment"]))

    def test_scoped_directives(self):
        for name, value in (
            ("x.cpp", "// NOLINT(readability-magic-numbers)"),
            ("x.h", "// clang-format off"),
            ("x.h", "// clang-format on"),
            ("x.py", "# noqa: F821"),
            ("x.py", "# type: ignore[attr-defined]"),
            ("x.sh", "# shellcheck disable=SC2086"),
        ):
            with self.subTest(value=value):
                self.assertEqual(self.scan(name, value), [(1, "directive")])
                self.assertEqual(self.scan(name, value + " reason"), [(1, "forbidden comment")])

    def test_broad_and_misplaced_suppressions(self):
        for name, value in (
            ("x.cpp", "// NOLINT"),
            ("x.py", "# noqa"),
            ("x.py", "# type: ignore"),
            ("x.ini", "# noqa: F821"),
            ("x.sh", "# shellcheck disable=all"),
        ):
            with self.subTest(value=value):
                self.assertEqual(self.scan(name, value), [(1, "forbidden comment")])
