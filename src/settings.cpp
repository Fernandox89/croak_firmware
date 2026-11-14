#include "settings.h"

#include <Preferences.h>

#include <atomic>

#include "config.h"
#include "secrets_include.h"

namespace {

Preferences prefs;
constexpr const char* NS = "settings";
std::atomic<uint32_t> interval{DEFAULT_INTERVAL_S};
String ssid;
String pass;

}  // namespace

namespace settings {

void begin() {
  prefs.begin(NS, true);
  interval = prefs.getUInt("interval", DEFAULT_INTERVAL_S);
  ssid = prefs.getString("ssid", WIFI_SSID);
  pass = prefs.getString("pass", WIFI_PASSWORD);
  prefs.end();
}

uint32_t intervalS() { return interval; }

void setIntervalS(uint32_t s, bool persist) {
  s = constrain(s, MIN_INTERVAL_S, MAX_INTERVAL_S);
  if (s == interval) return;
  interval = s;
  if (persist) {
    prefs.begin(NS, false);
    prefs.putUInt("interval", s);
    prefs.end();
  }
}

String wifiSsid() { return ssid; }
String wifiPassword() { return pass; }

void setWifiSsid(const String& value) {
  ssid = value;
  prefs.begin(NS, false);
  prefs.putString("ssid", value);
  prefs.end();
}

void setWifiPassword(const String& value) {
  pass = value;
  prefs.begin(NS, false);
  prefs.putString("pass", value);
  prefs.end();
}

}  // namespace settings
