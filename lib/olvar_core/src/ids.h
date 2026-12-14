#pragma once

#include <stddef.h>
#include <stdint.h>

bool isValidDeviceId(const char* id);

void deviceIdFromMac(const uint8_t mac[6], char out[13]);

void bootIdFromRandom(uint32_t r, char out[9]);

size_t telemetryTopic(const char* id, char* out, size_t cap);
size_t statusTopic(const char* id, char* out, size_t cap);
