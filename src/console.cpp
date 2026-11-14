#include "console.h"

#include <Arduino.h>

#include "alerts.h"
#include "calibration.h"
#include "cloud.h"
#include "config.h"
#include "diag.h"
#include "sensors.h"
#include "settings.h"

namespace {

String line;

void printReading(const Reading& r) {
  Serial.printf("pH: %s (%.3f V, %s, %s)\n", isnan(r.ph.value) ? "--" : String(r.ph.value, 2).c_str(), r.ph.sensorV,
                channelStatus(r.ph), calib::phLabel());
  Serial.printf("Turbidez: %s %% rel (%.3f V, %s)\n",
                isnan(r.turbidity.value) ? "--" : String(r.turbidity.value, 1).c_str(), r.turbidity.sensorV,
                channelStatus(r.turbidity));
  Serial.printf("TDS: %s ppm (%.3f V, %s)\n", isnan(r.tds.value) ? "--" : String(r.tds.value, 0).c_str(),
                r.tds.sensorV, channelStatus(r.tds));
  if (r.tempMeasured) {
    Serial.printf("Temperatura: %.2f °C (DS18B20)\n", r.tempC);
  } else {
    Serial.println("Temperatura: sin sensor, se compensa a 25 °C");
  }
}

float currentTemp(const Reading& r) { return r.tempMeasured ? r.tempC : ASSUMED_TEMP_C; }

void help() {
  Serial.println(
      "\nComandos de Croak:\n"
      "  leer                      mide una vez y muestra voltajes y valores\n"
      "  estado                    WiFi, Firebase, intervalo, calibración y umbrales\n"
      "  intervalo <s>             segundos entre mediciones (5–3600)\n"
      "  wifi ssid <nombre>        guarda el nombre de la red (admite espacios)\n"
      "  wifi pass <clave>         guarda la contraseña y reconecta\n"
      "  wifi borrar               borra la red guardada\n"
      "  diag                      últimos arranques: causa de reinicio y hasta dónde llegó\n"
      "  cal                       muestra la calibración guardada\n"
      "  cal ph7corto              con el BNC del módulo en corto: fija el punto de pH 7 (sin soluciones)\n"
      "  cal ph <valor>            electrodo en una solución de pH conocido (1 o 2 puntos)\n"
      "  cal turb limpia           sensor en agua limpia de referencia: índice 0\n"
      "  cal tds <ppm>             sonda en una solución de TDS conocido\n"
      "  cal reset ph|turb|tds     vuelve a los valores de fábrica\n"
      "  reiniciar                 reinicia la placa\n");
}

void status() {
  const alerts::Thresholds t = alerts::thresholds();
  Serial.printf("Firmware %s, dispositivo encendido hace %lu s\n", CROAK_FW_VERSION, millis() / 1000);
  Serial.printf("Red: %s (WiFi \"%s\", contraseña %s)\n", cloud::stateLabel(), settings::wifiSsid().c_str(),
                settings::wifiPassword().length() ? "guardada" : "sin guardar");
  Serial.printf("Intervalo: %lu s\n", (unsigned long)settings::intervalS());
  Serial.printf("Sensor de temperatura: %s\n", sensors::hasTemperatureSensor() ? "DS18B20 detectado" : "no detectado");
  Serial.printf("Umbrales: pH %.1f–%.1f, TDS <= %.0f ppm, turbidez <= %.0f %%, %u lecturas seguidas\n", t.phMin,
                t.phMax, t.tdsMax, t.turbidityMax, t.persist);
  Serial.printf("Alertas activas: %s\n", alerts::anyActive() ? "sí" : "no");
  Serial.println(calib::describe());
}

void handle(String cmd) {
  cmd.trim();
  if (!cmd.length()) return;
  String lower = cmd;
  lower.toLowerCase();
  bool ok = false;

  if (lower == "ayuda" || lower == "help" || lower == "?") {
    help();
  } else if (lower == "leer") {
    printReading(sensors::measure());
  } else if (lower == "estado") {
    status();
  } else if (lower.startsWith("intervalo ")) {
    settings::setIntervalS(cmd.substring(10).toInt(), true);
    Serial.printf("Intervalo: %lu s\n", (unsigned long)settings::intervalS());
  } else if (lower == "diag") {
    diag::print();
  } else if (lower == "diag borrar") {
    diag::clear();
    Serial.println("Registro borrado.");
  } else if (lower == "wifi borrar") {
    settings::clearWifi();
    cloud::requestReconnect();
    Serial.println("Red borrada.");
  } else if (lower.startsWith("wifi ssid ")) {
    settings::setWifiSsid(cmd.substring(10));
    Serial.printf("Red guardada: %s. Ahora: wifi pass <clave>\n", settings::wifiSsid().c_str());
  } else if (lower.startsWith("wifi pass ")) {
    settings::setWifiPassword(cmd.substring(10));
    cloud::requestReconnect();
    Serial.println("Contraseña guardada, reconectando...");
  } else if (lower == "cal") {
    Serial.println(calib::describe());
  } else if (lower == "cal ph7corto") {
    const Reading r = sensors::measure();
    Serial.println(calib::calibratePh(7.0f, r.ph.sensorV, currentTemp(r), ok));
  } else if (lower.startsWith("cal ph ")) {
    const Reading r = sensors::measure();
    Serial.println(calib::calibratePh(cmd.substring(7).toFloat(), r.ph.sensorV, currentTemp(r), ok));
  } else if (lower == "cal turb limpia") {
    const Reading r = sensors::measure();
    Serial.println(calib::calibrateTurbidityClear(r.turbidity.sensorV, ok));
  } else if (lower.startsWith("cal tds ")) {
    const Reading r = sensors::measure();
    Serial.println(calib::calibrateTds(cmd.substring(8).toFloat(), r.tds.sensorV, currentTemp(r), ok));
  } else if (lower == "cal reset ph") {
    calib::resetPh();
    Serial.println("pH en valores de fábrica.");
  } else if (lower == "cal reset turb") {
    calib::resetTurbidity();
    Serial.println("Turbidez en valores de fábrica.");
  } else if (lower == "cal reset tds") {
    calib::resetTds();
    Serial.println("TDS en valores de fábrica.");
  } else if (lower == "reiniciar") {
    ESP.restart();
  } else {
    Serial.println("Comando desconocido. Escribe \"ayuda\".");
  }
}

}  // namespace

namespace console {

void begin() { line.reserve(96); }

void poll() {
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      handle(line);
      line = "";
    } else if (line.length() < 120) {
      line += c;
    }
  }
}

}  // namespace console
