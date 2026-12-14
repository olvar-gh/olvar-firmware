#pragma once

#include <stdint.h>

class Backoff {
 public:
  Backoff(uint32_t minMs, uint32_t maxMs);
  uint32_t next(uint32_t rand01k);
  void reset();

 private:
  uint32_t min_;
  uint32_t max_;
  uint32_t base_;
};

class IntervalTimer {
 public:
  explicit IntervalTimer(uint32_t periodMs);
  bool due(uint32_t nowMs);
  void restart(uint32_t nowMs);

 private:
  uint32_t period_;
  uint32_t last_ = 0;
  bool started_ = false;
};
