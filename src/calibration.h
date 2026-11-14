// Calibración de los tres sensores, guardada en la memoria no volátil del ESP32 (sobrevive reinicios).
#pragma once

#include <Arduino.h>

struct Calibration {
  // pH = 7 + (phV7 - V) / pendiente. La pendiente se guarda referida a 25 °C y se ajusta con la temperatura.
  float phV7 = 2.50f;        // voltaje del módulo en pH 7 (típico del PH-4502C con el ajuste de offset)
  float phSlope25 = 0.18f;   // volts por unidad de pH a 25 °C (típico; se corrige con dos puntos)
  uint8_t phPoints = 0;      // 0 = valores de fábrica, 1 = un punto (offset), 2 = dos puntos
  float phP1Ph = NAN;        // primer punto, para completar la calibración de dos puntos
  float phP1V = NAN;

  float turbClearV = 4.20f;  // voltaje con agua limpia de referencia (SEN0189 típico a 5 V)
  bool turbCalibrated = false;

  float tdsK = 1.0f;         // factor de corrección contra una solución conocida
  bool tdsCalibrated = false;
};

namespace calib {

void load();
void save();
const Calibration& get();
void resetPh();
void resetTurbidity();
void resetTds();

// Conversión de voltaje del sensor a valor físico.
float phFromVoltage(float v, float tempC);
float turbidityIndex(float v);  // 0 = igual al agua de referencia, 100 = señal óptica bloqueada
float tdsFromVoltage(float v, float tempC);

// Calibración. Devuelven un mensaje para la consola; `ok` indica si se guardó.
String calibratePh(float knownPh, float v, float tempC, bool& ok);
String calibrateTurbidityClear(float v, bool& ok);
String calibrateTds(float knownPpm, float v, float tempC, bool& ok);

const char* phLabel();   // "fabrica", "1 punto", "2 puntos"
String describe();

}  // namespace calib
