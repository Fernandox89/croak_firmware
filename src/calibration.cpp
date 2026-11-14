#include "calibration.h"

#include <Preferences.h>

namespace {

Calibration cal;
Preferences prefs;
constexpr const char* NS = "calib";

float kelvinFactor(float tempC) { return (tempC + 273.15f) / 298.15f; }

// Fórmula publicada por DFRobot para el SEN0244, con compensación lineal de 2 %/°C.
float tdsRaw(float v, float tempC) {
  const float comp = 1.0f + 0.02f * (tempC - 25.0f);
  const float vc = v / comp;
  return (133.42f * vc * vc * vc - 255.86f * vc * vc + 857.39f * vc) * 0.5f;
}

}  // namespace

namespace calib {

void load() {
  prefs.begin(NS, true);
  cal.phV7 = prefs.getFloat("phV7", cal.phV7);
  cal.phSlope25 = prefs.getFloat("phS", cal.phSlope25);
  cal.phPoints = prefs.getUChar("phN", cal.phPoints);
  cal.phP1Ph = prefs.getFloat("phP1", NAN);
  cal.phP1V = prefs.getFloat("phP1V", NAN);
  cal.turbClearV = prefs.getFloat("turV", cal.turbClearV);
  cal.turbCalibrated = prefs.getBool("turC", false);
  cal.tdsK = prefs.getFloat("tdsK", cal.tdsK);
  cal.tdsCalibrated = prefs.getBool("tdsC", false);
  prefs.end();
}

void save() {
  prefs.begin(NS, false);
  prefs.putFloat("phV7", cal.phV7);
  prefs.putFloat("phS", cal.phSlope25);
  prefs.putUChar("phN", cal.phPoints);
  prefs.putFloat("phP1", cal.phP1Ph);
  prefs.putFloat("phP1V", cal.phP1V);
  prefs.putFloat("turV", cal.turbClearV);
  prefs.putBool("turC", cal.turbCalibrated);
  prefs.putFloat("tdsK", cal.tdsK);
  prefs.putBool("tdsC", cal.tdsCalibrated);
  prefs.end();
}

const Calibration& get() { return cal; }

void resetPh() {
  const Calibration def;
  cal.phV7 = def.phV7;
  cal.phSlope25 = def.phSlope25;
  cal.phPoints = 0;
  cal.phP1Ph = NAN;
  cal.phP1V = NAN;
  save();
}

void resetTurbidity() {
  cal.turbClearV = Calibration().turbClearV;
  cal.turbCalibrated = false;
  save();
}

void resetTds() {
  cal.tdsK = 1.0f;
  cal.tdsCalibrated = false;
  save();
}

float phFromVoltage(float v, float tempC) {
  const float slope = cal.phSlope25 * kelvinFactor(tempC);
  return 7.0f + (cal.phV7 - v) / slope;
}

float turbidityIndex(float v) {
  if (cal.turbClearV <= 0.1f) return NAN;
  const float idx = (cal.turbClearV - v) / cal.turbClearV * 100.0f;
  return constrain(idx, 0.0f, 100.0f);
}

float tdsFromVoltage(float v, float tempC) {
  const float ppm = tdsRaw(v, tempC) * cal.tdsK;
  return ppm < 0 ? 0 : ppm;
}

String calibratePh(float knownPh, float v, float tempC, bool& ok) {
  ok = false;
  if (knownPh < 0 || knownPh > 14) return "pH fuera de 0–14";
  const float kf = kelvinFactor(tempC);

  // Segundo punto: solo si el primero existe y está a más de 1.5 unidades de distancia.
  if (cal.phPoints == 1 && !isnan(cal.phP1Ph) && fabsf(knownPh - cal.phP1Ph) >= 1.5f) {
    const float slope = (cal.phP1V - v) / (knownPh - cal.phP1Ph);
    const float slope25 = slope / kf;
    if (slope25 < 0.05f || slope25 > 0.40f) {
      return "Pendiente fuera de rango (" + String(slope25 * 1000, 1) +
             " mV/pH). Revisa el electrodo, el divisor o que la solución sea la correcta.";
    }
    cal.phSlope25 = slope25;
    cal.phV7 = cal.phP1V + slope * (cal.phP1Ph - 7.0f);
    cal.phPoints = 2;
    save();
    ok = true;
    return "Calibración de pH de 2 puntos guardada. Pendiente " + String(slope25 * 1000, 1) + " mV/pH a 25 °C.";
  }

  // Primer punto (o reinicio de la calibración): ajusta el offset y conserva la pendiente.
  cal.phV7 = v + cal.phSlope25 * kf * (knownPh - 7.0f);
  cal.phPoints = 1;
  cal.phP1Ph = knownPh;
  cal.phP1V = v;
  save();
  ok = true;
  return "Punto de pH " + String(knownPh, 2) + " guardado (" + String(v, 3) +
         " V). Para dos puntos, repite con otra solución a 1.5 unidades o más de distancia.";
}

String calibrateTurbidityClear(float v, bool& ok) {
  ok = false;
  if (v < 1.0f) return "Voltaje demasiado bajo para agua limpia; revisa el sensor y su alimentación de 5 V.";
  cal.turbClearV = v;
  cal.turbCalibrated = true;
  save();
  ok = true;
  return "Referencia de agua limpia guardada: " + String(v, 3) + " V = índice 0.";
}

String calibrateTds(float knownPpm, float v, float tempC, bool& ok) {
  ok = false;
  const float raw = tdsRaw(v, tempC);
  if (knownPpm <= 0 || raw < 5) return "Lectura demasiado baja para calibrar; ¿la sonda está sumergida?";
  const float k = knownPpm / raw;
  if (k < 0.5f || k > 2.0f) return "Factor " + String(k, 3) + " fuera de 0.5–2.0; revisa la solución o la sonda.";
  cal.tdsK = k;
  cal.tdsCalibrated = true;
  save();
  ok = true;
  return "Factor TDS guardado: " + String(k, 3);
}

const char* phLabel() {
  switch (cal.phPoints) {
    case 1: return "1 punto";
    case 2: return "2 puntos";
    default: return "fabrica";
  }
}

String describe() {
  String s;
  s += "pH:        " + String(phLabel()) + ", V(pH7)=" + String(cal.phV7, 3) + " V, pendiente=" +
       String(cal.phSlope25 * 1000, 1) + " mV/pH @25°C\n";
  s += "Turbidez:  " + String(cal.turbCalibrated ? "calibrada" : "fabrica") + ", agua limpia=" +
       String(cal.turbClearV, 3) + " V\n";
  s += "TDS:       " + String(cal.tdsCalibrated ? "calibrado" : "fabrica") + ", k=" + String(cal.tdsK, 3);
  return s;
}

}  // namespace calib
