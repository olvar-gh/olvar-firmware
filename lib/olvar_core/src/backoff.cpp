#include "backoff.h"

Backoff::Backoff(uint32_t minMs, uint32_t maxMs)
    : min_(minMs), max_(maxMs < minMs ? minMs : maxMs), base_(minMs) {}

uint32_t Backoff::next(uint32_t rand01k) {
  constexpr uint32_t kScale = 1000;
  constexpr uint64_t kMinFactor = 800;
  constexpr uint64_t kMaxFactor = 1200;
  if (rand01k > kScale) rand01k = kScale;
  const uint64_t factor = kMinFactor + rand01k * (kMaxFactor - kMinFactor) / kScale;
  const uint64_t jittered = base_ * factor / kScale;
  const uint32_t delay = jittered > UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>(jittered);
  base_ = (base_ > max_ / 2) ? max_ : base_ * 2;
  return delay;
}

void Backoff::reset() { base_ = min_; }

IntervalTimer::IntervalTimer(uint32_t periodMs) : period_(periodMs) {}

bool IntervalTimer::due(uint32_t nowMs) {
  if (started_ && static_cast<uint32_t>(nowMs - last_) < period_) return false;
  restart(nowMs);
  return true;
}

void IntervalTimer::restart(uint32_t nowMs) {
  last_ = nowMs;
  started_ = true;
}
