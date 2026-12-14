#pragma once

#include <Arduino.h>

#include "pins.h"
#include "reading.h"

namespace olvar {

class SoilSensor {
 public:
  static constexpr size_t kSamples = 64;
  static constexpr size_t kTrimEachSide = 16;
  static constexpr uint32_t kSampleSpacingUs = 1000;
  static constexpr uint8_t kResolutionBits = 12;
  static constexpr int32_t kMaxRaw = (1 << kResolutionBits) - 1;

  explicit SoilSensor(uint8_t pin = pins::kSoil);

  void begin();
  OptI sampleRaw();

 private:
  uint8_t pin_;
};

}
