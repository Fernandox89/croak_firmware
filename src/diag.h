// Registro de arranques guardado en la flash, para diagnosticar la placa cuando no hay monitor serie
// (por ejemplo, alimentada con un cargador). Comando de consola: diag.
#pragma once

#include <Arduino.h>

namespace diag {

enum Stage : uint8_t { Booted = 0, WifiStarted = 1, WifiConnected = 2, CloudOk = 3 };

/** Anota un arranque nuevo con su causa de reinicio. Llamar una vez al inicio. */
void begin();
/** Avanza la etapa alcanzada en este arranque (solo se guarda si es mayor). */
void reach(Stage s);
/** Guarda el último motivo de desconexión del WiFi (códigos de ESP-IDF). */
void wifiDisconnected(uint8_t reason);
/** Imprime los últimos arranques, del más viejo al más reciente. */
void print();
/** Borra el registro. */
void clear();

}  // namespace diag
