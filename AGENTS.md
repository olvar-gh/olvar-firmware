# AGENTS.md

This repository is the Olvar sensor node: ESP32 firmware built with PlatformIO for the `esp32dev`
board. Hardware-independent logic lives in `lib/olvar_core/` as pure C++17 and is covered by host
tests in `test/native/`. The Arduino adapters (sensors, Wi-Fi, MQTT, settings store, provisioning
portal, serial console, status LED) live in `src/`, with on-board tests in `test/embedded/`.

[docs/DEVELOPMENT.md](docs/DEVELOPMENT.md) has the toolchain, layout, local defaults and what each
check proves. Read it instead of guessing.

## Checks

A task is done only when every check that CI ([`.github/workflows/ci.yml`](.github/workflows/ci.yml))
runs passes. Run them from the repository root:

```sh
python -m unittest
python scripts/check_no_comments.py
if git grep -I -n -e "$(printf '\342\200\224')" -e "$(printf '\302\267')"; then false; else test $? -eq 1; fi
pip install jsonschema==4.23.0
python -c "import json, jsonschema as j; s = json.load(open('docs/contract/telemetry.schema.json')); j.Draft202012Validator.check_schema(s); j.Draft202012Validator(s).validate(json.load(open('docs/contract/telemetry.example.json')))"
bash -n tools/sim_telemetry.sh
pio test -e native
pio test -e esp32dev --without-uploading --without-testing
pio run -e esp32dev
```

Running the on-board suite (`pio test -e esp32dev`) on a board erases its saved device ID and MQTT
settings; the compile-only command above never touches a board. Do not run it on a board unless
asked; see [On-board tests](docs/DEVELOPMENT.md#on-board-tests) for the suites that leave settings
alone.

## Repository rules

- No comments in code or configuration. Allowed are tool directives, shebangs, one label line per
  value in example env files, generator headers, and a short comment about something that cannot
  be changed (external API quirk, platform bug, third-party behaviour).
- In this repository `scripts/check_no_comments.py` enforces a narrower set, and CI fails on any
  other comment: it accepts only a shebang on the first line of a Python or shell script and the
  tool directives `// NOLINT(...)`, `// clang-format off` and `// clang-format on` in C and C++,
  `# noqa: CODE` and `# type: ignore[code]` in Python, and `# shellcheck disable=SCnnnn` in shell.
  Put any other note in documentation.
- Every tracked file must have a type the checker classifies. Markdown, `LICENSE` and the listed
  image formats are exempt.
- Do not use em dashes (U+2014) or middle dots (U+00B7) in tracked text, commit messages, or pull
  request titles and descriptions.

The full rules are in [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md#repository-rules).
