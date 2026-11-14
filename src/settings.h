// Ajustes que cambian en campo: intervalo de medición y red WiFi. Se guardan en memoria no volátil.
#pragma once

#include <Arduino.h>

namespace settings {

void begin();

uint32_t intervalS();
void setIntervalS(uint32_t s, bool persist);  // persist=false cuando viene de Firebase (ya está allá)

String wifiSsid();
String wifiPassword();
void setWifiSsid(const String& ssid);
void setWifiPassword(const String& pass);
/** Borra la red guardada (vuelve a la de secrets.h, si tiene). */
void clearWifi();

}  // namespace settings
