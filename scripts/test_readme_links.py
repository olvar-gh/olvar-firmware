import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
README = ROOT / "README.md"
LINK = re.compile(r"\]\(([^)\s]+)\)")


def relative_targets():
    for target in LINK.findall(README.read_text(encoding="utf-8")):
        if re.match(r"[a-z][a-z0-9+.-]*:", target) or target.startswith("#"):
            continue
        yield target.split("#", 1)[0]


class ReadmeLinks(unittest.TestCase):
    def test_relative_links_resolve(self):
        for target in relative_targets():
            with self.subTest(target=target):
                self.assertTrue((ROOT / target).exists())

    def test_contract_files_are_linked(self):
        targets = set(relative_targets())
        for name in ("docs/contract/telemetry.schema.json", "docs/contract/telemetry.example.json"):
            with self.subTest(name=name):
                self.assertIn(name, targets)


if __name__ == "__main__":
    unittest.main()
