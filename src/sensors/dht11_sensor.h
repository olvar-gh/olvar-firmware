#pragma once

#include <Arduino.h>

#include "dht11.h"
#include "pins.h"
#include "reading.h"

namespace olvar {

class Dht11Sensor {
 public:
  explicit Dht11Sensor(uint8_t pin = pins::kDht11);

  void begin();
  TempHumidity read();
  uint32_t dueAtMs() const { return throttle_.dueAtMs(millis()); }
  bool nextReplySettled() const { return throttle_.nextReplySettled(); }
  const Dht11Diag& diag() const { return diag_; }

 private:
  bool readFrame(uint8_t bytes[5]);
  void pullLineLow();
  void releaseLine();

  uint8_t pin_;
  Dht11Throttle throttle_;
  TempHumidity last_;
  Dht11Diag diag_;
};

}
