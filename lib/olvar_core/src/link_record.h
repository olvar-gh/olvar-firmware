#pragma once

#include <stddef.h>
#include <stdint.h>

namespace olvar {

enum class RestartCause : uint8_t { None, Supervisor, Command, Portal };

constexpr uint8_t kNoReason = 0xFF;

struct LinkRecord {
  uint32_t magic;
  uint8_t version;
  uint8_t resetReason;
  uint8_t cause;
  uint8_t wifiStatus;
  int8_t rssi;
  uint8_t wifiReason;
  uint8_t mqttReason;
  uint8_t resolveFailing;
  uint32_t uptimeS;
  uint32_t sinceAckS;
  uint32_t wifiDrops;
  uint32_t wifiRetries;
  uint32_t wifiResets;
  uint32_t mqttConnects;
  uint32_t mqttDrops;
  uint32_t ackTimeouts;
  uint32_t resolveFails;
  uint32_t fallbacks;
  uint32_t restartChain;
  uint32_t check;
};

constexpr uint32_t kLinkRecordMagic = 0x4C4B5231;
constexpr uint8_t kLinkRecordVersion = 1;

uint32_t linkRecordChecksum(const LinkRecord& r);
void sealLinkRecord(LinkRecord& r);
bool linkRecordValid(const LinkRecord& r);

LinkRecord newBootRecord(const LinkRecord* prev, uint8_t resetReason);

const char* restartCauseName(uint8_t cause);
const char* mqttReasonName(uint8_t reason);

struct LinkRecordNames {
  const char* resetReason;
  const char* wifiStatus;
  const char* wifiReason;
};

bool formatLinkRecord(const LinkRecord& r, const LinkRecordNames& names, const char* indent, char* out,
                      size_t cap);

}
