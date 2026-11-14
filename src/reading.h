// Estructura de una lectura completa. Viaja del ciclo de medición a la tarea de red por una cola de FreeRTOS,
// así que debe seguir siendo copiable byte a byte (sin String ni punteros).
#pragma once

#include <math.h>
#include <stdint.h>

enum ChannelFlag : uint8_t {
  FLAG_SATURATED = 1 << 0,     // el voltaje llegó al tope del ADC
  FLAG_NO_SIGNAL = 1 << 1,     // casi 0 V: sensor desconectado o sin alimentación
  FLAG_UNCALIBRATED = 1 << 2,  // se usan valores de fábrica, no una calibración propia
  FLAG_TEMP_ASSUMED = 1 << 3,  // la compensación usa 25 °C porque no hay sensor de temperatura
};

struct Channel {
  float adcMv = 0;      // lo que midió el pin del ESP32
  float sensorV = 0;    // voltaje real del sensor (antes del divisor)
  float value = NAN;    // valor interpretado (pH, índice de turbidez, ppm)
  uint8_t flags = 0;

  bool valid() const { return !(flags & (FLAG_SATURATED | FLAG_NO_SIGNAL)) && !isnan(value); }
};

struct Reading {
  uint32_t seq = 0;
  uint32_t uptimeS = 0;
  int64_t epochMs = 0;  // 0 si el reloj todavía no se sincroniza por internet
  Channel ph;
  Channel turbidity;
  Channel tds;
  float tempC = NAN;
  bool tempMeasured = false;
};

// Texto corto del estado de un canal, para el JSON y la consola.
inline const char* channelStatus(const Channel& c) {
  if (c.flags & FLAG_NO_SIGNAL) return "no_signal";
  if (c.flags & FLAG_SATURATED) return "saturated";
  return "ok";
}
