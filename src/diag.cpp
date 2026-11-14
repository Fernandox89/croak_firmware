#include "diag.h"

#include <Preferences.h>
#include <esp_system.h>

namespace {

constexpr const char* NS = "diag";
constexpr size_t N = 12;

struct Entry {
  uint8_t reset;    // esp_reset_reason_t
  uint8_t stage;    // diag::Stage
  uint8_t wifiErr;  // último motivo de desconexión del WiFi (0 = ninguno)
  uint8_t used;
};

Entry ring[N];
size_t current = N - 1;

void save() {
  Preferences p;
  p.begin(NS, false);
  p.putBytes("ring", ring, sizeof(ring));
  p.end();
}

const char* resetText(uint8_t r) {
  switch (r) {
    case ESP_RST_POWERON: return "encendido";
    case ESP_RST_BROWNOUT: return "BROWNOUT (falta de voltaje)";
    case ESP_RST_SW: return "reinicio por software";
    case ESP_RST_PANIC: return "error del programa";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_EXT: return "botón EN";
    case ESP_RST_DEEPSLEEP: return "despertar";
    default: return "desconocido";
  }
}

const char* stageText(uint8_t s) {
  switch (s) {
    case diag::WifiStarted: return "encendió el WiFi, no conectó";
    case diag::WifiConnected: return "conectó al WiFi, sin Firebase";
    case diag::CloudOk: return "envió datos a Firebase";
    default: return "no llegó a encender el WiFi";
  }
}

const char* wifiErrText(uint8_t r) {
  switch (r) {
    case 0: return "";
    case 2: case 15: case 204: return "contraseña o autenticación";
    case 201: return "no encontró la red";
    case 200: case 202: case 203: return "rechazo del punto de acceso";
    default: return "otro";
  }
}

}  // namespace

namespace diag {

void begin() {
  Preferences p;
  p.begin(NS, true);
  if (p.getBytesLength("ring") == sizeof(ring)) p.getBytes("ring", ring, sizeof(ring));
  p.end();
  memmove(ring, ring + 1, sizeof(Entry) * (N - 1));
  ring[N - 1] = {static_cast<uint8_t>(esp_reset_reason()), Booted, 0, 1};
  save();
}

void reach(Stage s) {
  if (s <= ring[current].stage) return;
  ring[current].stage = s;
  save();
}

void wifiDisconnected(uint8_t reason) {
  if (ring[current].wifiErr == reason) return;
  ring[current].wifiErr = reason;
  save();
}

void print() {
  Serial.println("Últimos arranques (el último es este):");
  int k = 0;
  for (size_t i = 0; i < N; i++) {
    const Entry& e = ring[i];
    if (!e.used) continue;
    Serial.printf("  %2d. causa: %-28s  llegó a: %s", ++k, resetText(e.reset), stageText(e.stage));
    if (e.wifiErr) Serial.printf("  (error WiFi %u: %s)", e.wifiErr, wifiErrText(e.wifiErr));
    Serial.println();
  }
  if (!k) Serial.println("  (vacío)");
}

void clear() {
  memset(ring, 0, sizeof(ring));
  ring[N - 1] = {static_cast<uint8_t>(esp_reset_reason()), Booted, 0, 1};
  save();
}

}  // namespace diag
