#ifndef PIO_UNIT_TESTING

#include <Arduino.h>

#include "app.h"

namespace {
olvar::App app;
}

void setup() { app.setup(); }

void loop() { app.loop(); }

#endif
