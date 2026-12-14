#pragma once

#include <stdint.h>

enum class SoilVerdict { Ok, Saturated, NoSignal, Noisy, Swapped, Stuck, Slow, SmallSpan };

struct SoilWindow {
  int32_t min, max, last;
  uint32_t settleMs;
};

constexpr int32_t kSoilSaturatedMin = 4000;
constexpr int32_t kSoilNoSignalMax = 300;
constexpr int32_t kSoilNoisyRange = 300;
constexpr int32_t kSoilSwappedMargin = 150;
constexpr int32_t kSoilStuckSpan = 150;
constexpr uint32_t kSoilSettleLimitMs = 15000;
constexpr int32_t kSoilSettleBandCounts = 30;
constexpr int32_t kSoilOkSpan = 600;
constexpr uint32_t kSoilNeverSettled = UINT32_MAX;

SoilVerdict judgeSoilCheck(const SoilWindow& air, const SoilWindow& water);
