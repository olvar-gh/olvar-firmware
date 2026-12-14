#pragma once

#include <stdint.h>

struct OptF { bool ok = false; float v = 0; };
struct OptI { bool ok = false; int32_t v = 0; };

struct TempHumidity {
  OptF temperature_c, humidity_pct;
};

enum class ClimateKind : uint8_t { None, Sht31, Dht11 };

struct Reading {
  OptF temperature_c, humidity_pct, lux;
  OptI soil_raw;
  ClimateKind climate_sensor = ClimateKind::None;
};

struct Meta {
  const char* device_id;
  const char* boot_id;
  uint32_t seq;
  uint32_t uptime_ms;
  const char* fw;
  OptI rssi_dbm;
};
