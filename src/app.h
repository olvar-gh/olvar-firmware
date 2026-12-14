#pragma once

#include <stdint.h>

#include "link_record.h"
#include "link_recovery.h"
#include "net/mqtt_link.h"
#include "status_led.h"

namespace olvar {

class TelemetrySchedule {
 public:
  static constexpr uint32_t kFirstDelayMs = 2000;

  TelemetrySchedule(uint32_t periodMs, uint32_t nowMs) : periodMs_(periodMs), next_(nowMs + periodMs) {}

  bool due(uint32_t nowMs, bool mqttConnected) {
    if (mqttConnected && !wasConnected_) next_ = nowMs + kFirstDelayMs;
    wasConnected_ = mqttConnected;
    if (static_cast<int32_t>(nowMs - next_) < 0) return false;
    next_ += periodMs_;
    if (static_cast<int32_t>(nowMs - next_) >= 0) skipMissedSlots(nowMs);
    return true;
  }

 private:
  void skipMissedSlots(uint32_t nowMs) { next_ = nowMs + periodMs_; }

  uint32_t periodMs_;
  uint32_t next_;
  bool wasConnected_ = false;
};

inline LedMode ledModeFor(bool wifiUp, bool mqttUp) {
  if (!wifiUp) return LedMode::NoWifi;
  return mqttUp ? LedMode::Online : LedMode::NoMqtt;
}

inline const char* mqttStateName(MqttSession::State s) {
  switch (s) {
    case MqttSession::State::Waiting: return "disconnected";
    case MqttSession::State::Connecting: return "connecting";
    case MqttSession::State::Connected: return "connected";
  }
  return "unknown";
}

}

#ifdef ARDUINO

#include "net/provisioning.h"
#include "net/wifi_link.h"
#include "sensors/bh1750_sensor.h"
#include "sensors/climate_sensor.h"
#include "sensors/i2c_bus.h"
#include "sensors/soil_sensor.h"
#include "serial_cli.h"
#include "settings.h"
#include "storage/settings_store.h"

namespace olvar {

class App {
 public:
  App();

  void setup();
  void loop();

 private:
  Reading readSensors();
  void sendTelemetry();
  void fillStatus(CliStatus& s);
  void recover();
  void updateLinkRecord();
  void printLinkRecord(const LinkRecord& r, const char* indent, char* out, size_t cap);
  [[noreturn]] void restart(RestartCause cause);

  I2cBus bus_;
  ClimateSensor climate_;
  Bh1750Sensor bh_;
  SoilSensor soil_;
  NvsKvStore kv_;
  SettingsStore store_;
  BootButton button_;
  WifiLink wifi_;
  MqttLink mqtt_;
  StatusLed led_;
  SerialCli console_;
  TelemetrySchedule schedule_;
  LinkRecovery recovery_;
  uint32_t wifiUps_ = 0;
  uint32_t recordAtMs_ = 0;
  LinkRecord previousBootRecord_ = {};
  bool previousBootRecordValid_ = false;
  char linkStatusText_[1200] = {};
  bool telemetryAwaitsFreshSample_ = false;
  uint32_t freshSampleAtMs_ = 0;
  Settings settings_;
  char bootId_[9] = {};
};

}

#endif
