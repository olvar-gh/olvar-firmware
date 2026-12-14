#include "dht11_sensor.h"

namespace olvar {

namespace {

constexpr uint32_t kNoStartSignalAfterPowerUpMs = 2000;
constexpr uint32_t kStartLowMinMs = 18;
constexpr uint32_t kStartLowMaxMs = 30;
constexpr uint32_t kStartLowMs = 20;
static_assert(kStartLowMs >= kStartLowMinMs && kStartLowMs <= kStartLowMaxMs,
              "the DHT11 datasheet start signal is 18-30 ms low");

portMUX_TYPE dhtMux = portMUX_INITIALIZER_UNLOCKED;

struct Dht11PinLine {
  uint8_t pin;
  int level() { return digitalRead(pin); }
  uint32_t us() { return micros(); }
};

}

Dht11Sensor::Dht11Sensor(uint8_t pin) : pin_(pin) {}

void Dht11Sensor::begin() {
  pinMode(pin_, OUTPUT_OPEN_DRAIN | PULLUP);
  releaseLine();
}

void Dht11Sensor::pullLineLow() { digitalWrite(pin_, LOW); }

void Dht11Sensor::releaseLine() { digitalWrite(pin_, HIGH); }

TempHumidity Dht11Sensor::read() {
  uint32_t now = millis();
  if (now < kNoStartSignalAfterPowerUpMs) delay(kNoStartSignalAfterPowerUpMs - now);
  if (!throttle_.due(millis())) return last_;
  uint8_t bytes[5];
  last_ = readFrame(bytes) ? dht11Decode(bytes) : TempHumidity{};
  const uint32_t transactionEndMs = millis();
  throttle_.mark(transactionEndMs, last_.temperature_c.ok);
  return last_;
}

bool Dht11Sensor::readFrame(uint8_t bytes[5]) {
  uint32_t t0 = micros();
  pullLineLow();
  delay(kStartLowMs);

  Dht11Pulses pulses;
  Dht11PinLine line{pin_};
  portENTER_CRITICAL(&dhtMux);
  releaseLine();
  uint32_t startLowUs = micros() - t0;
  dht11WalkReply(line, pulses);
  portEXIT_CRITICAL(&dhtMux);
  releaseLine();

  diag_ = dht11Diagnose(pulses);
  diag_.read = true;
  diag_.atMs = millis();
  diag_.startLowUs = startLowUs;
  if (pulses.stage != Dht11Stage::Done) return false;
  for (size_t i = 0; i < 5; ++i) bytes[i] = diag_.bytes[i];
  return true;
}

}
