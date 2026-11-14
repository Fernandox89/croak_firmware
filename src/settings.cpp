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

// Acepta el valor con o sin comillas (wifi ssid "Mi red"): las comillas no son parte del nombre.
String unquote(String v) {
  v.trim();
  if (v.length() >= 2 && ((v[0] == '"' && v[v.length() - 1] == '"') || (v[0] == '\'' && v[v.length() - 1] == '\''))) {
    v = v.substring(1, v.length() - 1);
  }
  return v;
}

}  // namespace

namespace settings {

void begin() {
  prefs.begin(NS, true);
  interval = prefs.getUInt("interval", DEFAULT_INTERVAL_S);
  ssid = unquote(prefs.isKey("ssid") ? prefs.getString("ssid") : String(WIFI_SSID));
  pass = unquote(prefs.isKey("pass") ? prefs.getString("pass") : String(WIFI_PASSWORD));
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
  ssid = unquote(value);
  prefs.begin(NS, false);
  prefs.putString("ssid", ssid);
  prefs.end();
}

void setWifiPassword(const String& value) {
  pass = unquote(value);
  prefs.begin(NS, false);
  prefs.putString("pass", pass);
  prefs.end();
}

void clearWifi() {
  ssid = "";
  pass = "";
  prefs.begin(NS, false);
  prefs.remove("ssid");
  prefs.remove("pass");
  prefs.end();
}

}  // namespace settings
