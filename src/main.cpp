// Croak — firmware del monitor de calidad del agua (pH, turbidez y TDS) para ESP32 y ESP32-S3.
//
// Núcleo 1 (loop): consola serial y ciclo de medición.
// Núcleo 0 (tarea "cloud"): WiFi, Firebase, alertas y Telegram.

#include <Arduino.h>

#ifdef CROAK_DISABLE_BROWNOUT
#include "soc/rtc_cntl_reg.h"
#endif

#include "alerts.h"
#include "calibration.h"
#include "cloud.h"
#include "config.h"
#include "console.h"
#include "diag.h"
#include "sensors.h"
#include "settings.h"

namespace {

uint32_t lastMeasure = 0;
uint32_t seq = 0;
bool lastReadingValid = true;

// LED de estado.
// Placa con LED RGB (ESP32-S3): azul = conectando, verde = en línea, morado = sin internet,
// amarillo = sensor sin señal, rojo = alerta activa.
// Placa con LED de un color (ESP32 clásico): fijo = en línea, parpadeo lento = conectando,
// destello cada 2 s = sin internet, parpadeo rápido = alerta activa.
void updateLed() {
#if defined(PIN_STATUS_LED) || !defined(RGB_BUILTIN)
#ifdef PIN_STATUS_LED
  static bool init = false;
  if (!init) {
    pinMode(PIN_STATUS_LED, OUTPUT);
    init = true;
  }
  const uint32_t t = millis();
  bool on;
  if (alerts::anyActive()) {
    on = (t / 125) % 2;
  } else {
    switch (cloud::state()) {
      case cloud::State::Online: on = true; break;
      case cloud::State::Connecting: on = (t / 500) % 2; break;
      default: on = (t % 2000) < 100; break;
    }
  }
#ifdef STATUS_LED_ACTIVE_LOW
  on = !on;
#endif
  digitalWrite(PIN_STATUS_LED, on ? HIGH : LOW);
#endif
#else
  static uint32_t last = 0;
  if (millis() - last < 250) return;
  last = millis();
  const uint8_t lvl = 24;  // bajo para no deslumbrar en el video
  if (alerts::anyActive()) {
    neopixelWrite(RGB_BUILTIN, lvl, 0, 0);
  } else if (!lastReadingValid) {
    neopixelWrite(RGB_BUILTIN, lvl, lvl, 0);
  } else {
    switch (cloud::state()) {
      case cloud::State::Online: neopixelWrite(RGB_BUILTIN, 0, lvl, 0); break;
      case cloud::State::Connecting: neopixelWrite(RGB_BUILTIN, 0, 0, lvl); break;
      default: neopixelWrite(RGB_BUILTIN, lvl / 2, 0, lvl); break;
    }
  }
#endif
}

void measureAndSubmit() {
  Reading r = sensors::measure();
  r.seq = ++seq;
  r.epochMs = cloud::epochMs();
  lastReadingValid = r.ph.valid() && r.turbidity.valid() && r.tds.valid();

  Serial.printf("#%lu  pH %s  turb %s%%  TDS %s ppm  temp %s  [%s]\n", (unsigned long)r.seq,
                r.ph.valid() ? String(r.ph.value, 2).c_str() : channelStatus(r.ph),
                r.turbidity.valid() ? String(r.turbidity.value, 1).c_str() : channelStatus(r.turbidity),
                r.tds.valid() ? String(r.tds.value, 0).c_str() : channelStatus(r.tds),
                r.tempMeasured ? (String(r.tempC, 1) + "C").c_str() : "25C supuesta", cloud::stateLabel());
  cloud::submit(r);
}

}  // namespace

void setup() {
#ifdef CROAK_DISABLE_BROWNOUT
  // Solo para alimentaciones débiles (cable o puerto USB que no aguantan el pico del WiFi). Sin el
  // detector, una caída de voltaje puede causar fallas raras en vez de un reinicio limpio.
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);
#endif
  Serial.begin(115200);
  delay(300);
  Serial.printf("\nCroak %s — escribe \"ayuda\" para ver los comandos\n", CROAK_FW_VERSION);

  diag::begin();
  settings::begin();
  calib::load();
  alerts::begin();
  sensors::begin();
  console::begin();
  cloud::begin();
}

void loop() {
  console::poll();
  if (!lastMeasure || millis() - lastMeasure >= settings::intervalS() * 1000UL) {
    lastMeasure = millis();
    measureAndSubmit();
  }
  updateLed();
  delay(10);
}
