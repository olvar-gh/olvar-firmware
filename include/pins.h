#pragma once

#include <stdint.h>

namespace olvar {
namespace pins {

constexpr uint8_t kI2cSda = 21;
constexpr uint8_t kI2cScl = 22;
constexpr uint8_t kSoil = 34;
constexpr uint8_t kDht11 = 4;
constexpr uint8_t kLed = 2;
constexpr uint8_t kBoot = 0;

constexpr uint8_t kSht31Addr = 0x44;
constexpr uint8_t kSht31AltAddr = 0x45;
constexpr uint8_t kBh1750Addr = 0x23;

constexpr uint8_t kFirstAdc1Gpio = 32;
constexpr uint8_t kLastAdc1Gpio = 39;
static_assert(kSoil >= kFirstAdc1Gpio && kSoil <= kLastAdc1Gpio,
              "the soil sensor must be on ADC1: ADC2 cannot be read while Wi-Fi is on");

}
}

#ifndef OLVAR_INTERVAL_S
#define OLVAR_INTERVAL_S 60
#endif
