#pragma once

#include <stddef.h>
#include <stdint.h>

#include "settings.h"

namespace olvar {

constexpr uint32_t kPortalTimeoutMs = 5UL * 60UL * 1000UL;
constexpr uint32_t kLongPressMs = 3000;
constexpr uint32_t kButtonDebounceMs = 30;

constexpr size_t kApSsidSize = 19;
void apSsid(const uint8_t mac[6], char out[kApSsidSize]);

constexpr size_t kApPasswordSize = 11;
void apPasswordFromRandom(uint32_t r0, uint32_t r1, char out[kApPasswordSize]);

bool shouldOpenPortal(bool hasWifiCredentials, bool portalFlag, bool settingsValid);

struct PortalForm {
  const char* device_id;
  const char* mqtt_host;
  const char* mqtt_port;
  const char* mqtt_pass;
};

bool settingsFromForm(const PortalForm& form, const Settings& current, Settings& out, const char** err);

enum class SubmitAction {
  Reject,
  NeedWifi,
  SaveNow,
  JoinWifi,
};
SubmitAction submitAction(bool formValid, bool wifiSubmitted, bool hasWifiCredentials);

enum class PortalStep {
  Wait,
  Save,
  WifiFailed,
  Reopen,
  Closed,
};
PortalStep portalStep(bool joinPending, bool joinedNewWifi, bool portalActive);

PortalStep afterSaveFailed(bool joinedNewWifi);

bool safeForHtmlAttr(const char* s);
const char* redisplayValue(const char* submitted, const char* fallback);

bool portalExpired(uint32_t lastStationSeenMs, uint32_t nowMs);

bool bootNormallyAfterTimeout(bool hasWifiCredentials, const Settings& current);

class LongPressDetector {
 public:
  bool update(bool pressed, uint32_t nowMs);

 private:
  bool started_ = false;
  bool releasedSinceFirstPoll_ = false;
  bool raw_ = false;
  bool stable_ = false;
  uint32_t rawSinceMs_ = 0;
  uint32_t pressedAtMs_ = 0;
};

}

#ifdef ARDUINO
#include <WiFiManager.h>

#include "../storage/settings_store.h"

namespace olvar {

bool hasWifiCredentials();

class BootButton {
 public:
  void begin();
  bool poll();

 private:
  LongPressDetector detector_;
};

class Provisioning {
 public:
  explicit Provisioning(SettingsStore& store) : store_(store) {}

  bool needed(const Settings& current);
  [[noreturn]] void run(const Settings& current);

 private:
  void onSubmit(bool fromWifiPage);
  void rejectSubmit(const char* reason);
  void resetFields(const Settings& shown);
  void forwardWifiSaveThenRestoreFields(const Settings& shown);
  void claimSaveRoutes();
  [[noreturn]] void restartAfterTimeout(const char* why);

  class WifiSaveForwardingManager : public WiFiManager {
   public:
    void forwardWifiSave() { handleWifiSave(); }
  };

  SettingsStore& store_;
  WifiSaveForwardingManager wm_;
  Settings current_;
  Settings pending_;
  bool joinPending_ = false;
  bool restartPending_ = false;
  uint32_t restartAtMs_ = 0;
  char banner_[192] = {};
  char portText_[6] = {};
  WiFiManagerParameter* devId_ = nullptr;
  WiFiManagerParameter* host_ = nullptr;
  WiFiManagerParameter* port_ = nullptr;
  WiFiManagerParameter* pass_ = nullptr;
};

}
#endif
