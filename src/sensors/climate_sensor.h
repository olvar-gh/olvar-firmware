#pragma once

#include "dht11_sensor.h"
#include "i2c_bus.h"
#include "reading.h"
#include "sht31_sensor.h"

namespace olvar {

class ClimateSensor {
 public:
  using Kind = ClimateKind;

  explicit ClimateSensor(I2cBus& bus);

  bool begin();
  uint32_t prepare();
  TempHumidity readPrepared();
  TempHumidity read();

  Kind kind() const { return kind_; }
  const Dht11Diag& dhtDiag() const { return dht_.diag(); }
  uint32_t dhtDueAtMs() const { return dht_.dueAtMs(); }
  const char* name() const { return name_; }

 private:
  bool detect();

  I2cBus& bus_;
  Sht31Sensor sht44_, sht45_;
  Dht11Sensor dht_;
  Sht31Sensor* sht_ = nullptr;
  Kind kind_ = Kind::None;
  ClimatePublishGate gate_;
  char name_[16] = "none";
};

}
