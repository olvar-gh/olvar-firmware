# Development

Everything you need to work on the firmware itself: toolchain, layout, checks, local defaults,
version stamping, the telemetry simulator and the repository rules. For first contact with real
hardware, follow [BRINGUP.md](BRINGUP.md) instead.

## Toolchain

| Tool | Version | Where it is pinned |
|---|---|---|
| PlatformIO Core | 6.x locally, `6.1.19` in CI | `.github/workflows/ci.yml` |
| ESP32 platform | `espressif32 @ 8.0.0` (framework `arduino`) | `platformio.ini` |
| Libraries | ArduinoJson `7.4.3`, SHT31 `0.5.3`, BH1750 `1.3.0`, espMqttClient `1.7.3`, WiFiManager `2.0.17` | `platformio.ini` |
| Python | 3.12 in CI | `.github/workflows/ci.yml` |

Install PlatformIO Core with `brew install platformio`, `pipx install platformio` or the VS Code
"PlatformIO IDE" extension. The native tests also need a host C++ compiler:
`xcode-select --install` on macOS, `build-essential` on Debian or Ubuntu.

Exact platform and library pins keep local and CI builds on the same versions and prevent
unexpected upgrades.

## Repository layout

| Path | What it holds |
|---|---|
| `lib/olvar_core/` | Hardware-independent logic in pure C++17 without `Arduino.h`: ADC filter, sanitiser, telemetry JSON, IDs and topics, settings model, CLI parser, backoff, link recovery, soil check, DHT11 decoding. Tested on the host. |
| `src/` | Arduino adapters (sensors, Wi-Fi, MQTT, NVS settings store, provisioning portal, serial console, status LED) and the entry point `src/main.cpp`. |
| `include/pins.h` | GPIO numbers, I2C addresses and the telemetry interval `OLVAR_INTERVAL_S` (60 s). |
| `test/native/` | Host tests, run with `pio test -e native` and in CI. |
| `test/embedded/` | On-board tests for the hardware adapters, run with `pio test -e esp32dev` and compiled in CI. |
| `docs/contract/` | Telemetry JSON schema and an example payload. |
| `scripts/` | `version.py` (build version stamp) and `check_no_comments.py` with its tests. |
| `tools/sim_telemetry.sh` | MQTT telemetry simulator. |

The embedded tests link `src/` (`test_build_src = yes`) to exercise the adapters. The
`#ifndef PIO_UNIT_TESTING` guard in `src/main.cpp` lets each test supply its own `setup()` and
`loop()`.

## Checks

CI ([`.github/workflows/ci.yml`](../.github/workflows/ci.yml)) runs these on every push to `main`
and every pull request. Run them locally before you open a pull request:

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

| Check | What it proves |
|---|---|
| `python -m unittest` | The comment checker's own tests pass. |
| `python scripts/check_no_comments.py` | Every tracked file is classified and no code or configuration file has a forbidden comment. |
| `git grep` for U+2014 and U+00B7 | No em dash and no middle dot anywhere in the tree. |
| `jsonschema` | The schema is valid Draft 2020-12 and the example payload matches it. |
| `bash -n` | The simulator script parses. |
| `pio test -e native` | All host tests of `lib/olvar_core` and the adapter logic pass. |
| `pio test -e esp32dev --without-uploading --without-testing` | Every on-board test suite compiles and links for the ESP32 without a board. |
| `pio run -e esp32dev` | The firmware builds. |

CI fetches the full Git history (`fetch-depth: 0`) so Git can choose an unambiguous short hash
for the version stamp.

## On-board tests

> [!WARNING]
> Running the full on-board suite erases the board's saved device ID and MQTT settings.
> `pio test -e esp32dev` uploads and runs `test_settings_store`, which clears the `olvar` NVS
> namespace. Reflash the firmware and [provision the board again](PROVISIONING.md) afterwards.

To compile the on-board tests without touching the board:

```sh
pio test -e esp32dev --without-uploading --without-testing
```

To check only the wiring, run the two suites that leave the settings alone, as described in
[WIRING.md](WIRING.md#checking-the-wiring-with-the-on-board-tests):

```sh
pio test -e esp32dev -f embedded/test_i2c_bus
pio test -e esp32dev -f embedded/test_sensors -v
```

## Local development defaults

The build needs no secrets. Wi-Fi and MQTT settings are entered in the provisioning portal and
stored in NVS. For development fallbacks, copy `secrets.example.ini` to `secrets.ini` and edit it:

```sh
cp secrets.example.ini secrets.ini
```

| Build flag | Example value |
|---|---|
| `OLVAR_DEFAULT_DEVICE_ID` | `"olvar-dev01"` |
| `OLVAR_DEFAULT_MQTT_HOST` | `"192.168.1.10"` |
| `OLVAR_DEFAULT_MQTT_PORT` | `1883` |
| `OLVAR_DEFAULT_MQTT_PASS` | `"change-me"` |

`secrets.ini` is gitignored. Never commit it. Settings saved in the portal always take priority
over these defaults; the full fallback order is in [PROVISIONING.md](PROVISIONING.md#what-is-stored).

PlatformIO loads the empty build flags from `secrets.defaults.ini` first, then applies any
overrides from `secrets.ini` (`extra_configs` in `platformio.ini`). Keep the `[secrets]` section
out of `platformio.ini`, because settings there would override both extra files.

## Version stamping

The firmware version is `custom_fw_version` in `platformio.ini`. The pre-build script
`scripts/version.py` appends the Git short hash and defines the result as `OLVAR_FW_VERSION`, for
example `0.1.0+a1b2c3d`. The board prints it at boot and in `status`, and sends it as `fw` in every
telemetry message. Builds outside a Git checkout use the bare version. Release history is in
[CHANGELOG.md](../CHANGELOG.md).

## Telemetry simulator

`tools/sim_telemetry.sh` publishes realistic telemetry and status messages so the gateway and the
app can be developed without hardware. It needs `openssl` and `mosquitto_pub`
(`brew install mosquitto` or `apt install mosquitto-clients`).

`HOST`, `DEVICE` and `PASS` are required, and the broker must know the device ID as an MQTT user
with that password. The simplest broker is the dev broker of
[olvar-gateway](https://github.com/olvar-gh/olvar-gateway#quick-start): from a clone of that repository,
`docker compose -f dev/compose.yml up -d` starts Mosquitto on `127.0.0.1:1883` with the seeded device
`olvar-a1b2c3` and the test password `olvar-dev` (its `dev/compose.yml` lists every dev user). Use
only test passwords here, because other local users can see `PASS` in the command line of
`mosquitto_pub`. To publish three readings two seconds apart:

```sh
HOST=localhost DEVICE=olvar-a1b2c3 PASS=olvar-dev INTERVAL=2 COUNT=3 tools/sim_telemetry.sh
```

On a real Pi, create the device's broker user first as [BRINGUP.md](BRINGUP.md#3-create-the-devices-broker-user-on-the-pi) describes.

| Variable | Default | Meaning |
|---|---|---|
| `HOST` | required | Broker host. |
| `DEVICE` | required | Device ID, MQTT client ID and username. Must match `^[a-z0-9][a-z0-9-]{2,31}$` and must not be `olvar-gateway`. |
| `PASS` | required | MQTT password of that device. |
| `PORT` | `1883` | Broker port. |
| `INTERVAL` | `60` | Seconds between readings. |
| `COUNT` | `0` | Readings to send before exiting; `0` runs until Ctrl-C. |
| `CLIMATE` | `sht31` | `sht31`, `dht11` for the fallback sensor, or `none` to omit `climate_sensor`. |
| `NULL_EVERY` | `0` | Send `temperature_c` as `null` on every nth reading; `0` disables it. |
| `REBOOT_EVERY` | `0` | Start a new `boot_id` after each group of n readings and reset `seq` and uptime; `0` disables it. |
| `FW` | `0.1.0+sim0000` | Value of the `fw` field. |

The simulator publishes a retained `online` status at start and after each simulated reboot, and a
retained `offline` when it exits or is interrupted.

## Repository rules

- No comments in code or configuration. Allowed are tool directives, shebangs, one label line per
  value in example env files, generator headers, and a short comment about something that cannot
  be changed (external API quirk, platform bug, third-party behaviour).
- In this repository `scripts/check_no_comments.py` enforces a narrower set, and CI fails on any
  other comment: it accepts only a shebang on the first line of a Python or shell script and the
  tool directives `// NOLINT(...)`, `// clang-format off` and `// clang-format on` in C and C++,
  `# noqa: CODE` and `# type: ignore[code]` in Python, and `# shellcheck disable=SCnnnn` in shell.
  Put any other note in documentation.
- Express intent through names, types and small functions, and enforce constraints with types,
  tests or CI.
- Put setup notes in documentation and change history in commits or pull requests.
- Run `python -m unittest` and `python scripts/check_no_comments.py` to test the checker and scan
  tracked files. CI rejects unclassified files, checks code and configuration, parses JSON strictly
  and exempts Markdown, `LICENSE` and the listed image formats (`.png`, `.jpg`, `.jpeg`, `.gif`,
  `.webp`, `.ico`).
- The checker treats `#` in shell, YAML, ignore and INI files and `;` in INI files as potential
  comments, even inside quotes.
- Do not use em dashes (U+2014) or middle dots (U+00B7) in tracked text, commit messages, or pull
  request titles and descriptions.
