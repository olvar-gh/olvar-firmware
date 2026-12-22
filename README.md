<div align="center">

# olvar-firmware

ESP32 sensor firmware for Olvar, the houseplant you can talk to. Reads soil moisture, light, temperature and humidity once a minute and publishes them over MQTT.

[![CI](https://github.com/olvar-gh/olvar-firmware/actions/workflows/ci.yml/badge.svg)](https://github.com/olvar-gh/olvar-firmware/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![PlatformIO 6.1.19](https://img.shields.io/badge/PlatformIO-6.1.19-F6822B?logo=platformio&logoColor=white)](https://platformio.org)
[![espressif32 8.0.0](https://img.shields.io/badge/espressif32-8.0.0-E7352C?logo=espressif&logoColor=white)](https://github.com/platformio/platform-espressif32)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)](lib/olvar_core)

</div>

Olvar turns a houseplant into someone you can talk to: a sensor node in the pot measures how it is
doing, a backend gives it moods, a care streak and a voice that checks in on its own and, when
configured, sends notifications, and an app lets you chat with it and log care. This repository is
the sensor node: ESP32 firmware that reads its sensors once a minute and publishes over MQTT.

## Highlights

- **One reading a minute.** Soil moisture, light, temperature and humidity in one small JSON
  message with a strict [schema](docs/contract/telemetry.schema.json).
- **Phone setup, no reflashing.** A captive Wi-Fi portal stores your network and broker settings;
  hold BOOT for 3 seconds to change them later.
- **Works with the parts you have.** Uses an SHT31 when one answers and falls back to a DHT11, and
  reports which one it found.
- **Recovers on its own.** Reconnects Wi-Fi and MQTT, remembers the broker's last good address and
  restarts after a long outage, keeping a record of why.
- **Honest data.** A failed read is sent as `null`, never as a stale value or NaN.
- **Tested without a board.** The logic lives in a hardware-independent core covered by host
  tests, and a simulator stands in for the device.

## How the pieces fit

```mermaid
flowchart LR
  subgraph home [Home network]
    fw["ESP32 sensor node<br/>olvar-firmware"] -- "MQTT, once a minute" --> gw["Raspberry Pi gateway<br/>olvar-gateway"]
  end
  gw -- "HTTPS" --> sb["Supabase<br/>Postgres and Edge Functions"]
  sb <--> ai["Claude"]
  sb <--> app["Web and iOS app<br/>olvar-dashboard"]
  classDef current stroke-width:4px
  class fw current
```

| Repository | Role |
|---|---|
| **olvar-firmware** (this repository) | ESP32 sensor node that reads soil, light, temperature and humidity and publishes them over MQTT |
| [olvar-gateway](https://github.com/olvar-gh/olvar-gateway) | Raspberry Pi bridge into Supabase, plus the backend: schema, moods, care streak and the plant agent that answers with Claude, checks in and sends push |
| [olvar-dashboard](https://github.com/olvar-gh/olvar-dashboard) | Expo app for desktop web and iOS: the conversation, widgets, care logging and notifications |

The firmware only talks MQTT on the local network. It never reaches Supabase or the internet.

## Quick start

1. Install [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html)
   and a host C++ compiler (`xcode-select --install` on macOS, `build-essential` on Linux):

   ```sh
   pipx install platformio
   ```

2. Clone the repository and run the host tests:

   ```sh
   git clone https://github.com/olvar-gh/olvar-firmware.git
   cd olvar-firmware
   pio test -e native
   ```

3. Build, flash over USB and open the serial monitor at 115200 baud:

   ```sh
   pio run -e esp32dev
   pio run -e esp32dev -t upload && pio device monitor
   ```

4. Provision the board. The serial monitor prints the setup network `olvar-setup-xxxxxx` and its
   one-time password. Join it from a phone, open `http://192.168.4.1`, pick your 2.4 GHz Wi-Fi and
   enter the broker's address, port and the device's MQTT password. Details:
   [PROVISIONING.md](docs/PROVISIONING.md).

> [!TIP]
> No hardware yet? Start the dev broker from a clone of
> [olvar-gateway](https://github.com/olvar-gh/olvar-gateway#quick-start)
> (`docker compose -f dev/compose.yml up -d`). It accepts the seeded device `olvar-a1b2c3` with the
> test password `olvar-dev`. With `openssl` and `mosquitto_pub` installed, the simulator then
> publishes three readings two seconds apart ([options](docs/DEVELOPMENT.md#telemetry-simulator)):
>
> ```sh
> HOST=localhost DEVICE=olvar-a1b2c3 PASS=olvar-dev INTERVAL=2 COUNT=3 tools/sim_telemetry.sh
> ```

With real hardware, [BRINGUP.md](docs/BRINGUP.md) walks from the wiring check to telemetry on the Pi.

## Hardware

| Part | Measures | Connection |
|---|---|---|
| ESP32-WROOM-32D, 38-pin dev board (`esp32dev`) | | USB power; status LED on GPIO2, BOOT button on GPIO0 |
| SHT31 | Temperature, humidity | I2C at `0x44` or `0x45`, SDA GPIO21, SCL GPIO22 |
| DHT11 (fallback when no SHT31 answers) | Temperature, humidity | GPIO4 with a 10 kΩ pull-up to 3V3 |
| GY-302 (BH1750) | Light in lux | I2C at `0x23`, same bus |
| Capacitive soil moisture probe | Soil moisture as a raw 12-bit ADC count | GPIO34 (ADC1) |

Every sensor runs on **3V3**, never 5 V. Wiring, the DHT11 variant and a soil probe check: [WIRING.md](docs/WIRING.md).

## Telemetry

| Topic | QoS | Retained | Payload |
|---|---|---|---|
| `olvar/v1/<device_id>/telemetry` | 1 | No | One JSON reading every 60 s |
| `olvar/v1/<device_id>/status` | 1 | Yes | `online`, or `offline` as the last will |

The `device_id` defaults to `olvar-` plus the last three MAC bytes and is also the MQTT client ID
and username. The payload is defined by [telemetry.schema.json](docs/contract/telemetry.schema.json):

```json
{"device_id":"olvar-a1b2c3","boot_id":"9f3c07ab","seq":42,"uptime_ms":2520311,"temperature_c":23.41,"humidity_pct":51.07,"lux":312.5,"soil_raw":2210,"climate_sensor":"sht31","rssi_dbm":-61,"fw":"0.1.0+a1b2c3d"}
```

<details>
<summary>Serial console and status LED</summary>

The serial console runs at 115200 baud and accepts these commands:

| Command | What it does |
|---|---|
| `status` | Version, IDs, Wi-Fi and MQTT state, sequence, free heap and the link record |
| `raw` | One reading of every sensor, for a wiring check (a DHT11 repeats its last read within 2 s) |
| `soilcheck` | Guided air and water check of the soil probe with a verdict (about 2 minutes) |
| `dhtwatch` | Reads the DHT11 every 2 s for 30 s, for a breath test |
| `portal` | Reboot into the Wi-Fi and MQTT setup portal |
| `reboot` | Restart the board |
| `help` | List the commands |

The status LED blinks slowly without Wi-Fi, fast without MQTT, and flashes once per message sent.

</details>

> [!NOTE]
> Firmware updates are over USB only (no OTA), and MQTT is unencrypted on the LAN with one password
> per device. Soil calibration lives in the dashboard; the firmware sends only `soil_raw`.

## Development

CI ([`ci.yml`](.github/workflows/ci.yml)) runs these checks in this order on pushes to `main` and on pull requests; [DEVELOPMENT.md](docs/DEVELOPMENT.md#checks) explains each one:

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

### Layout

| Path | Contents |
|---|---|
| [`lib/olvar_core/`](lib/olvar_core) | Hardware-independent C++17 logic, tested on the host |
| [`src/`](src) | Arduino adapters for sensors, Wi-Fi, MQTT, settings, console and LED |
| [`include/pins.h`](include/pins.h) | GPIO numbers, I2C addresses and the telemetry interval |
| [`test/`](test) | Host tests in `native/`, on-board tests in `embedded/` |
| [`tools/sim_telemetry.sh`](tools/sim_telemetry.sh) | Telemetry simulator |

> [!WARNING]
> The on-board test suite (`pio test -e esp32dev`) **erases the saved device ID and MQTT
> settings**. Reflash and [provision the board again](docs/PROVISIONING.md) afterwards, or run only
> the wiring tests described in [DEVELOPMENT.md](docs/DEVELOPMENT.md#on-board-tests).

## Documentation

| Document | Contents |
|---|---|
| [BRINGUP.md](docs/BRINGUP.md) | From a bare board to telemetry on the Pi, step by step |
| [WIRING.md](docs/WIRING.md) | Wiring, the DHT11 variant and the soil probe check |
| [PROVISIONING.md](docs/PROVISIONING.md) | Setup portal, stored settings and starting over |
| [DEVELOPMENT.md](docs/DEVELOPMENT.md) | Toolchain, layout, checks, local defaults, version stamping, simulator and repository rules |
| [PLAN.md](docs/PLAN.md) | Design, research and decisions |
| [docs/contract/](docs/contract/telemetry.schema.json) | Telemetry schema and [example](docs/contract/telemetry.example.json) |
| [CHANGELOG.md](CHANGELOG.md) | Release history |

## Project status and contributing

Olvar is a personal project built around one plant. It is not a general release, but everything you
need to build your own is public in these three repositories. Build one, open an issue when
something is unclear or broken, and send pull requests.

Code and configuration stay comment-free, and no tracked text uses em dashes or middle dots.
The full rules are in [DEVELOPMENT.md](docs/DEVELOPMENT.md#repository-rules).

## License

[MIT](LICENSE)
