# olvar-firmware

ESP32 firmware for Olvar, a plant monitor. It reads temperature, humidity, light and soil
moisture once a minute and publishes them over MQTT to the Olvar gateway on a Raspberry Pi.
The design and the telemetry contract are in [docs/PLAN.md](docs/PLAN.md); what changed per
release is in [CHANGELOG.md](CHANGELOG.md).

## Where it fits

Olvar is three repositories:

- **olvar-firmware** (this one): the ESP32 sensor node.
- **olvar-gateway**: Mosquitto and a bridge on a Raspberry Pi 3B that store the telemetry in a
  hosted Supabase project, plus the database schema and the Claude-backed plant chat.
- **olvar-dashboard**: the Expo app, deployed to Cloudflare Pages on the web and built locally
  for iOS.

The firmware only talks MQTT on the local network; it never reaches Supabase or the internet.

## Hardware

- 38-pin **ESP32-WROOM-32D** dev board (PlatformIO board `esp32dev`) on an expansion board,
  powered over USB.
- Temperature and humidity: an **SHT31** on I2C (0x44 or 0x45), or as a fallback a **DHT11** on
  **GPIO4**. The firmware uses whichever answers at boot and reports it in telemetry as
  `climate_sensor`.
- Light: a **GY-302 (BH1750)** on I2C 0x23. I2C is GPIO21 (SDA) / GPIO22 (SCL).
- Soil: a generic **capacitive soil moisture probe** on **GPIO34** (ADC1), powered from 3V3.

Wiring, including the DHT11 variant: [docs/WIRING.md](docs/WIRING.md).

## Quick start

1. Install PlatformIO Core 6.x (`brew install platformio`, `pipx install platformio`, or the
   VS Code "PlatformIO IDE" extension). Native tests also need a host compiler
   (`xcode-select --install` on macOS, `build-essential` on Debian/Ubuntu).
2. Run the host tests and build the firmware:
   ```sh
   pio test -e native
   pio run -e esp32dev
   ```
3. Flash over USB and open the serial monitor (115200 baud):
   ```sh
   pio run -e esp32dev -t upload && pio device monitor
   ```
4. Join the board's `olvar-setup-xxxxxx` Wi-Fi from a phone and enter your Wi-Fi network and the
   broker's address: [docs/PROVISIONING.md](docs/PROVISIONING.md).

## Local dev defaults (optional)

The build needs no secrets. Wi-Fi and MQTT settings are entered in the provisioning portal
and stored in NVS. For dev fallbacks, copy `secrets.example.ini` to `secrets.ini` and edit it.
`secrets.ini` is gitignored. Never commit it. Portal settings take priority over these defaults.

PlatformIO loads empty build flags from `secrets.defaults.ini` first, then applies any
overrides from `secrets.ini`. Keep the `[secrets]` section out of `platformio.ini` because
settings there would override both extra files.

## Telemetry

One JSON message every 60 s on `olvar/v1/<device_id>/telemetry` (QoS 1), plus a retained
`online`/`offline` on `olvar/v1/<device_id>/status`. The exact payload is in
[docs/contract/telemetry.schema.json](docs/contract/telemetry.schema.json) with an example in
[docs/contract/telemetry.example.json](docs/contract/telemetry.example.json).

### Simulate a device

Install `openssl` and `mosquitto_pub` (`brew install mosquitto` or `apt install mosquitto-clients`).
Set `PASS` to a test broker password. Other local users can see it in the command line of
`mosquitto_pub`. To publish three readings with the device ID as the MQTT username, run

```sh
HOST=localhost DEVICE=olvar-dev01 PASS="$PASS" COUNT=3 tools/sim_telemetry.sh
```

The simulator uses port `1883` and sends a reading every 60 seconds. Set `PORT` and
`INTERVAL` to change them. Omit `COUNT` or set it to zero to run until Ctrl-C.
`CLIMATE` defaults to `sht31`. Use `dht11` for the fallback sensor or `none` to omit the field.
`NULL_EVERY=n` sets the temperature to `null` on every nth reading. `REBOOT_EVERY=n`
starts a new boot ID after each group of n readings and resets sequence and uptime.
Both options default to zero (disabled).

## Layout

- `lib/olvar_core/`: hardware-independent logic (pure C++17, no `Arduino.h`), tested natively.
- `src/`: Arduino adapters (sensors, Wi-Fi, MQTT, NVS, serial console, LED) and the entry point.
- `include/pins.h`: GPIO numbers, I2C addresses, telemetry interval.
- `test/native/`: host tests (`pio test -e native`), run in CI.
- `test/embedded/`: on-board tests for the hardware adapters. **Running the full suite erases
  the board's saved device ID and MQTT settings.** `pio test -e esp32dev` uploads and runs
  `test_settings_store`, which clears the `olvar` NVS namespace. Reflash the firmware and
  [provision the board again](docs/PROVISIONING.md) afterwards. To compile without touching
  the board, run `pio test -e esp32dev --without-uploading --without-testing`.
  The tests link `src/` (`test_build_src = yes`) to exercise the adapters. The
  `#ifndef PIO_UNIT_TESTING` guard in `src/main.cpp` lets each test supply `setup()` and `loop()`.
- `tools/sim_telemetry.sh`: MQTT telemetry simulator.

The firmware version is `custom_fw_version` in `platformio.ini`; `scripts/version.py`
appends the git short hash (e.g. `0.1.0+a1b2c3d`) as `OLVAR_FW_VERSION`. The board prints it at
boot, in `status`, and sends it as `fw` in every message.
CI fetches the full Git history so Git can choose an unambiguous short hash.
Builds without Git use the bare version. Exact ESP32 platform and library pins keep
local and CI builds on the same versions and prevent unexpected upgrades.

## Repository rules

Keep code and configuration comment-free. Express intent through names, types and small
functions. Enforce constraints with types, tests or CI. Put setup notes in documentation
and change history in commits or pull requests. The only explanatory comment allowed is
a short note about an unavoidable external quirk. Keep necessary shebangs and narrowly
scoped tool directives. Run `python -m unittest` and `python scripts/check_no_comments.py`
to test the checker and scan tracked files. CI rejects unclassified files, checks code and
configuration, parses JSON strictly and exempts Markdown, `LICENSE` and listed image formats.
The checker treats `#` in shell, YAML, ignore and INI files and `;` in INI files as potential
comments, even inside quotes.

Do not use em dashes (U+2014) or middle dots (U+00B7) in tracked text, commit messages
and pull request titles and descriptions.

## Bring-up

First time with real hardware: follow [docs/BRINGUP.md](docs/BRINGUP.md), from the wiring check to
seeing telemetry arrive on the Pi.

## License

[MIT](LICENSE).
