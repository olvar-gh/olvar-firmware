#pragma once

#include <BH1750.h>

#include "i2c_bus.h"
#include "reading.h"

namespace olvar {

class Bh1750Sensor {
 public:
  static constexpr uint32_t kMeasureMaxMs = 180;
  static constexpr uint32_t kReadBudgetMs = 200;

  explicit Bh1750Sensor(I2cBus& bus, uint8_t addr = pins::kBh1750Addr);

  bool begin();
  OptF read();

 private:
  I2cBus& bus_;
  BH1750 bh_;
  uint8_t addr_;
};

}
