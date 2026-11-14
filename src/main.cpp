// Croak — firmware del monitor de calidad del agua (pH, turbidez y TDS) para ESP32-S3.
//
// Núcleo 1 (loop): consola serial y ciclo de medición.
// Núcleo 0 (tarea "cloud"): WiFi, Firebase, alertas y Telegram.

#include <Arduino.h>

#include "alerts.h"
#include "calibration.h"
#include "cloud.h"
#include "config.h"
#include "console.h"
#include "sensors.h"
#include "settings.h"

namespace {

uint32_t lastMeasure = 0;
uint32_t seq = 0;
bool lastReadingValid = true;

// LED RGB de la placa: azul = conectando, verde = en línea, morado = sin internet,
// amarillo = sensor sin señal, rojo = alerta activa.
void updateLed() {
#ifdef RGB_BUILTIN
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
  Serial.begin(115200);
  delay(300);
  Serial.printf("\nCroak %s — escribe \"ayuda\" para ver los comandos\n", CROAK_FW_VERSION);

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
