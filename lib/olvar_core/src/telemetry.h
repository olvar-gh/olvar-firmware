#pragma once

#include <stddef.h>

#include "reading.h"

size_t buildTelemetryJson(const Reading& r, const Meta& m, char* out, size_t cap);

const char* climateSensorId(ClimateKind k);
