#include "bh1750_sensor.h"

namespace olvar {

namespace {
constexpr uint8_t kOneTimeHighRes = BH1750::ONE_TIME_HIGH_RES_MODE;
constexpr float kCountsPerLuxAtDefaultMtreg = 1.2f;
constexpr uint32_t kLibraryFixedDelaysMs = 20;
}

constexpr uint32_t kCommandWriteMarginMs = 5;
static_assert(Bh1750Sensor::kMeasureMaxMs + I2cBus::kTimeoutMs + kCommandWriteMarginMs <
                  Bh1750Sensor::kReadBudgetMs,
              "BH1750 read() must fit the 200 ms budget even when the final read times out");
static_assert(Bh1750Sensor::kMeasureMaxMs + I2cBus::kTimeoutMs + kLibraryFixedDelaysMs >
                  Bh1750Sensor::kReadBudgetMs,
              "the library's configure()/readLightLevel() delays would break the budget, so read() "
              "sends the one-time command itself");

Bh1750Sensor::Bh1750Sensor(I2cBus& bus, uint8_t addr) : bus_(bus), bh_(addr), addr_(addr) {}

bool Bh1750Sensor::begin() {
  return bh_.begin(BH1750::ONE_TIME_HIGH_RES_MODE, addr_, &bus_.wire());
}

OptF Bh1750Sensor::read() {
  OptF r;
  TwoWire& wire = bus_.wire();
  wire.beginTransmission(addr_);
  wire.write(kOneTimeHighRes);
  if (wire.endTransmission() != 0) {
    bus_.reportResult(false);
    return r;
  }
  uint32_t start = millis();
  while (millis() - start < kMeasureMaxMs) delay(1);
  bool ok = wire.requestFrom(addr_, static_cast<uint8_t>(2)) == 2;
  bus_.reportResult(ok);
  if (!ok) return r;
  uint16_t counts = static_cast<uint16_t>(wire.read()) << 8;
  counts |= static_cast<uint16_t>(wire.read());
  r = {true, counts / kCountsPerLuxAtDefaultMtreg};
  return r;
}

}
