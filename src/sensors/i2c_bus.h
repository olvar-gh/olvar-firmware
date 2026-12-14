#pragma once

#include <Arduino.h>
#include <Wire.h>

#include "pins.h"

namespace olvar {

class I2cBus {
 public:
  static constexpr uint32_t kClockHz = 100000;
  static constexpr uint8_t kFailuresBeforeRecovery = 3;
  static constexpr uint16_t kTimeoutMs = 10;

  explicit I2cBus(TwoWire& wire = Wire, uint8_t sda = pins::kI2cSda, uint8_t scl = pins::kI2cScl);

  bool begin();
  TwoWire& wire() { return wire_; }

  size_t scan(uint8_t* found, size_t cap);
  bool probe(uint8_t addr);

  void reportResult(bool ok);
  void recover();

  uint8_t consecutiveFailures() const { return failures_; }
  uint32_t recoveries() const { return recoveries_; }

 private:
  void clockOutStuckSlave();
  void sendStop();

  TwoWire& wire_;
  uint8_t sda_, scl_;
  uint8_t failures_ = 0;
  uint32_t recoveries_ = 0;
};

}
