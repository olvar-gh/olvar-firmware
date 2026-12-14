import unittest
from pathlib import Path

from scripts.check_no_comments import findings, language


class CommentChecks(unittest.TestCase):
    def scan(self, name, source):
        return list(findings(language(Path(name)), source))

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

    def test_c_and_cpp_report_each_comment_at_its_start(self):
        source = 'int n; /* a\n b */ /** c */\n"//" // d\n/\\\n/ e'
        for name in ("x.c", "x.h", "x.cpp"):
            with self.subTest(name=name):
                self.assertEqual(self.scan(name, source), [
                    (1, "forbidden comment"), (2, "forbidden comment"),
                    (3, "forbidden comment"), (4, "forbidden comment"),
                ])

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
