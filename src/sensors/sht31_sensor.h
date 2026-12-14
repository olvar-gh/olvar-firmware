#pragma once

#include <SHT31.h>

#include "i2c_bus.h"
#include "reading.h"

namespace olvar {

class Sht31Sensor {
 public:
  explicit Sht31Sensor(I2cBus& bus, uint8_t addr = pins::kSht31Addr);

  uint8_t address() const { return addr_; }

  bool begin();
  TempHumidity read();

 private:
  I2cBus& bus_;
  uint8_t addr_;
  SHT31 sht_;
  bool started_ = false;
};

}
