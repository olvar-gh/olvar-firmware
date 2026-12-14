#pragma once

#include <stdint.h>

struct Settings {
  char device_id[33] = {};
  char mqtt_host[64] = {};
  uint16_t mqtt_port = 1883;
  char mqtt_pass[65] = {};
};

bool validate(const Settings& s, const char** err);
