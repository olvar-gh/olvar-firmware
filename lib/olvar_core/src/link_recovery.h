#pragma once

#include <stddef.h>
#include <stdint.h>

namespace olvar {

class WifiRetry {
 public:
  static constexpr uint32_t kDownMs = 30000;

  explicit WifiRetry(uint32_t nowMs) : since_(nowMs) {}

  bool poll(uint32_t nowMs, bool connected) {
    if (connected) {
      since_ = nowMs;
      return false;
    }
    if (static_cast<uint32_t>(nowMs - since_) < kDownMs) return false;
    since_ = nowMs;
    return true;
  }

 private:
  uint32_t since_;
};

class LinkRecovery {
 public:
  enum class Action : uint8_t { None, ResetWifi, Restart };

  static constexpr uint32_t kWifiResetMs = 100000;
  static constexpr uint32_t kRestartMs = 10UL * 60UL * 1000UL;

  Action poll(uint32_t nowMs, uint32_t msSinceAck) {
    if (msSinceAck >= kRestartMs) return Action::Restart;
    if (msSinceAck < kWifiResetMs) {
      resetPending_ = false;
      return Action::None;
    }
    if (resetPending_ && static_cast<uint32_t>(nowMs - lastReset_) < kWifiResetMs) return Action::None;
    resetPending_ = true;
    lastReset_ = nowMs;
    return Action::ResetWifi;
  }

 private:
  bool resetPending_ = false;
  uint32_t lastReset_ = 0;
};

uint32_t ipv4(uint8_t a, uint8_t b, uint8_t c, uint8_t d);
bool parseIpv4(const char* s, uint32_t& out);
bool formatIpv4(uint32_t ip, char* out, size_t cap);

constexpr size_t kBrokerMemoLen = 16 + 64;
bool formatBrokerMemo(uint32_t ip, const char* host, char* out, size_t cap);
uint32_t parseBrokerMemo(const char* memo, const char* host);

class BrokerAddress {
 public:
  enum class Source : uint8_t { None, Resolved, Remembered };

  static constexpr uint8_t kMdnsRestartAfter = 2;

  void remember(uint32_t ip) { known_ = ip; }
  uint32_t known() const { return known_; }

  uint32_t choose(uint32_t resolved) {
    if (resolved != 0) {
      failStreak_ = 0;
      source_ = Source::Resolved;
      candidate_ = resolved;
      return resolved;
    }
    if (failStreak_ < UINT8_MAX) ++failStreak_;
    ++failures_;
    candidate_ = known_;
    source_ = known_ != 0 ? Source::Remembered : Source::None;
    if (known_ != 0) ++fallbacks_;
    return known_;
  }

  bool connected() {
    if (candidate_ == 0 || candidate_ == known_) return false;
    known_ = candidate_;
    return true;
  }

  bool mdnsRestartDue() const { return failStreak_ != 0 && failStreak_ % kMdnsRestartAfter == 0; }
  bool failing() const { return failStreak_ != 0; }
  Source source() const { return source_; }
  uint32_t failures() const { return failures_; }
  uint32_t fallbacks() const { return fallbacks_; }

 private:
  uint32_t known_ = 0;
  uint32_t candidate_ = 0;
  uint8_t failStreak_ = 0;
  Source source_ = Source::None;
  uint32_t failures_ = 0;
  uint32_t fallbacks_ = 0;
};

}
