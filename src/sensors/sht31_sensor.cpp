#include "sht31_sensor.h"

#include <math.h>

namespace olvar {

namespace {
constexpr bool kFastLowRepeatability = false;
}

Sht31Sensor::Sht31Sensor(I2cBus& bus, uint8_t addr) : bus_(bus), addr_(addr), sht_(addr, &bus.wire()) {}

bool Sht31Sensor::begin() {
  started_ = sht_.begin() && sht_.heatOff();
  return started_;
}

TempHumidity Sht31Sensor::read() {
  TempHumidity r;
  if (!started_ && !begin()) {
    bus_.reportResult(false);
    return r;
  }
  bool ok = sht_.read(kFastLowRepeatability);
  bus_.reportResult(ok);
  if (!ok) {
    started_ = false;
    return r;
  }
  float t = sht_.getTemperature();
  float h = sht_.getHumidity();
  r.temperature_c = {isfinite(t), t};
  r.humidity_pct = {isfinite(h), h};
  return r;
}

}
