// Reglas de alerta. Solo avisan después de DEFAULT_PERSIST lecturas seguidas fuera del intervalo (y lo mismo
// para volver a la normalidad), para no alarmar por un pico al abrir una llave.
// Una lectura inválida nunca cuenta como "dentro de rango": genera su propio aviso de sensor.
#pragma once

#include <Arduino.h>

#include "reading.h"

namespace alerts {

struct Thresholds {
  float phMin;
  float phMax;
  float tdsMax;
  float turbidityMax;
  uint8_t persist;
};

struct Event {
  char param[16];   // "ph", "tds", "turbidity", "sensor_ph"...
  bool active;      // true = empieza la alerta, false = se normaliza
  float value;
  char message[200];
};

void begin();
Thresholds thresholds();
void setThresholds(const Thresholds& t);

// Evalúa una lectura y escribe hasta `max` eventos nuevos en `out`. Devuelve cuántos.
uint8_t evaluate(const Reading& r, Event* out, uint8_t max);
bool anyActive();

}  // namespace alerts
