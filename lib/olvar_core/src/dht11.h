#pragma once

#include <stddef.h>
#include <stdint.h>

#include "reading.h"

namespace olvar {

constexpr size_t kDht11Bits = 40;
constexpr uint16_t kDht11OneMinUs = 50;
constexpr uint32_t kDht11PhaseTimeoutUs = 100;

void dht11PulsesToBytes(const uint16_t highUs[kDht11Bits], uint8_t bytes[5]);

enum class Dht11Stage : uint8_t { Release, NoResponse, Response, Data, Done };

struct Dht11Pulses {
  Dht11Stage stage = Dht11Stage::Release;
  uint8_t bits = 0;
  uint16_t highUs[kDht11Bits] = {};
};

namespace detail {

template <typename Line>
bool dht11WaitWhile(Line& line, int level, uint16_t& us) {
  uint32_t t0 = line.us();
  uint32_t dt = 0;
  while (line.level() == level) {
    dt = line.us() - t0;
    if (dt > kDht11PhaseTimeoutUs) return false;
  }
  us = static_cast<uint16_t>(dt);
  return true;
}

}

template <typename Line>
void dht11WalkReply(Line& line, Dht11Pulses& p) {
  constexpr int kLow = 0, kHigh = 1;
  uint16_t us = 0;
  p.bits = 0;
  p.stage = Dht11Stage::Release;
  if (!detail::dht11WaitWhile(line, kLow, us)) return;
  p.stage = Dht11Stage::NoResponse;
  if (!detail::dht11WaitWhile(line, kHigh, us)) return;
  p.stage = Dht11Stage::Response;
  if (!detail::dht11WaitWhile(line, kLow, us) || !detail::dht11WaitWhile(line, kHigh, us)) return;
  p.stage = Dht11Stage::Data;
  for (; p.bits < kDht11Bits; ++p.bits) {
    if (!detail::dht11WaitWhile(line, kLow, us)) return;
    if (!detail::dht11WaitWhile(line, kHigh, p.highUs[p.bits])) return;
  }
  p.stage = Dht11Stage::Done;
}

struct Dht11Diag {
  bool read = false;
  uint32_t atMs = 0;
  uint32_t startLowUs = 0;
  Dht11Stage stage = Dht11Stage::Release;
  uint8_t bits = 0;
  uint8_t bytes[5] = {};
  bool checksumOk = false;
  uint8_t zeros = 0, ones = 0;
  uint16_t zeroMinUs = 0, zeroMaxUs = 0, oneMinUs = 0, oneMaxUs = 0;
};

Dht11Diag dht11Diagnose(const Dht11Pulses& p);

size_t formatDht11Diag(const Dht11Diag& d, char* out, size_t cap);

TempHumidity dht11Decode(const uint8_t bytes[5]);

class Dht11Throttle {
 public:
  static constexpr uint32_t kMinIntervalMs = 2000;

  bool due(uint32_t nowMs) const { return !started_ || nowMs - lastEndMs_ >= kMinIntervalMs; }
  uint32_t dueAtMs(uint32_t nowMs) const { return due(nowMs) ? nowMs : lastEndMs_ + kMinIntervalMs; }

  void mark(uint32_t endMs, bool answered) {
    started_ = true;
    lastEndMs_ = endMs;
    if (answered && answered_ < kWarmupReplies) ++answered_;
  }

  bool nextReplySettled() const { return answered_ >= kWarmupReplies; }

 private:
  static constexpr uint8_t kWarmupReplies = 2;
  bool started_ = false;
  uint32_t lastEndMs_ = 0;
  uint8_t answered_ = 0;
};

class ClimatePublishGate {
 public:
  void prepared(bool dht, bool answered, bool settled) {
    preparedDht_ = dht;
    primed_ = !dht || (answered && settled);
  }

  bool publish(bool dht) {
    bool ok = primed_ && (!dht || preparedDht_);
    primed_ = primed_ && !dht;
    return ok;
  }

 private:
  bool primed_ = false;
  bool preparedDht_ = false;
};

}
