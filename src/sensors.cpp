#include "sensors.h"

#include <DallasTemperature.h>
#include <OneWire.h>

#include <algorithm>

#include "calibration.h"
#include "config.h"

namespace {

OneWire oneWire(PIN_ONEWIRE);
DallasTemperature ds18b20(&oneWire);
bool tempSensorFound = false;

// Toma ADC_SAMPLES muestras calibradas (mV), descarta el 25 % más bajo y el 25 % más alto, y promedia el resto.
// Así se eliminan picos del WiFi y de la fuente conmutada sin mover la lectura.
float sampleMv(uint8_t pin) {
  static uint16_t buf[ADC_SAMPLES];
  for (uint16_t i = 0; i < ADC_SAMPLES; i++) {
    buf[i] = analogReadMilliVolts(pin);
    delayMicroseconds(ADC_SAMPLE_GAP_US);
  }
  std::sort(buf, buf + ADC_SAMPLES);
  const uint16_t from = ADC_SAMPLES / 4;
  const uint16_t to = ADC_SAMPLES - ADC_SAMPLES / 4;
  uint32_t sum = 0;
  for (uint16_t i = from; i < to; i++) sum += buf[i];
  return static_cast<float>(sum) / (to - from);
}

Channel readChannel(uint8_t pin, float divider) {
  Channel c;
  c.adcMv = sampleMv(pin);
  c.sensorV = c.adcMv / 1000.0f / divider;
  if (c.adcMv >= ADC_SATURATION_MV) c.flags |= FLAG_SATURATED;
  if (c.adcMv <= ADC_NO_SIGNAL_MV) c.flags |= FLAG_NO_SIGNAL;
  return c;
}

// Alta impedancia en vez de LOW: deja el módulo TDS realmente "flotando" mientras se mide el pH.
void tdsPower(bool on) {
  if (on) {
    pinMode(PIN_TDS_POWER, OUTPUT);
    digitalWrite(PIN_TDS_POWER, HIGH);
  } else {
    digitalWrite(PIN_TDS_POWER, LOW);
    pinMode(PIN_TDS_POWER, INPUT);
  }
}

// Lee la conversión pedida en el ciclo anterior y pide la siguiente (no bloquea los 750 ms del DS18B20).
bool readTemperature(float& out) {
  if (!tempSensorFound) return false;
  const float t = ds18b20.getTempCByIndex(0);
  ds18b20.requestTemperatures();
  // -127 = desconectado; 85 = valor de encendido antes de la primera conversión.
  if (t == DEVICE_DISCONNECTED_C || t == 85.0f || t < -10.0f || t > 80.0f) return false;
  out = t;
  return true;
}

}  // namespace

namespace sensors {

void begin() {
  analogReadResolution(12);
  for (uint8_t pin : {PIN_PH, PIN_TURBIDITY, PIN_TDS}) {
    pinMode(pin, INPUT);
    analogSetPinAttenuation(pin, ADC_11db);
  }
  tdsPower(false);

  ds18b20.begin();
  tempSensorFound = ds18b20.getDeviceCount() > 0;
  if (tempSensorFound) {
    ds18b20.setResolution(12);
    ds18b20.setWaitForConversion(false);
    ds18b20.requestTemperatures();
  }
}

bool hasTemperatureSensor() { return tempSensorFound; }

Reading measure() {
  Reading r;
  r.uptimeS = millis() / 1000;

  float t;
  r.tempMeasured = readTemperature(t);
  r.tempC = r.tempMeasured ? t : NAN;
  const float compTemp = r.tempMeasured ? t : ASSUMED_TEMP_C;
  const uint8_t tempFlag = r.tempMeasured ? 0 : FLAG_TEMP_ASSUMED;
  const Calibration& cal = calib::get();

  // 1) pH y turbidez, con el TDS apagado.
  tdsPower(false);
  r.ph = readChannel(PIN_PH, PH_DIVIDER);
  r.turbidity = readChannel(PIN_TURBIDITY, TURBIDITY_DIVIDER);

  // 2) TDS solo, y se vuelve a apagar.
  tdsPower(true);
  delay(TDS_SETTLE_MS);
  r.tds = readChannel(PIN_TDS, TDS_DIVIDER);
  tdsPower(false);

  // 3) Conversión a valores físicos. Una lectura inválida queda como NAN, nunca como "agua bien".
  if (!(r.ph.flags & (FLAG_SATURATED | FLAG_NO_SIGNAL))) {
    r.ph.value = calib::phFromVoltage(r.ph.sensorV, compTemp);
  }
  if (cal.phPoints == 0) r.ph.flags |= FLAG_UNCALIBRATED;
  r.ph.flags |= tempFlag;

  if (!(r.turbidity.flags & (FLAG_SATURATED | FLAG_NO_SIGNAL))) {
    r.turbidity.value = calib::turbidityIndex(r.turbidity.sensorV);
  }
  if (!cal.turbCalibrated) r.turbidity.flags |= FLAG_UNCALIBRATED;

  // El TDS en agua muy pura da casi 0 V; no se marca como "sin señal" mientras el módulo esté alimentado.
  r.tds.flags &= ~FLAG_NO_SIGNAL;
  if (!(r.tds.flags & FLAG_SATURATED)) {
    r.tds.value = calib::tdsFromVoltage(r.tds.sensorV, compTemp);
  }
  if (!cal.tdsCalibrated) r.tds.flags |= FLAG_UNCALIBRATED;
  r.tds.flags |= tempFlag;

  return r;
}

}  // namespace sensors
