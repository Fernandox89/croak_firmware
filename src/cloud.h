// Todo lo que usa la red vive en una tarea propia (núcleo 0): WiFi, hora, sesión de Firebase, envío de lecturas,
// lectura de la configuración, alertas y Telegram. El ciclo de medición solo deja lecturas en una cola,
// así una red lenta nunca retrasa ni bloquea las mediciones.
#pragma once

#include "reading.h"

namespace cloud {

enum class State : uint8_t { Disabled, Connecting, Online, Error };

void begin();
bool submit(const Reading& r);  // no bloquea; si la cola está llena descarta la más vieja
State state();
const char* stateLabel();
int64_t epochMs();              // 0 si la hora no está sincronizada
void requestReconnect();        // tras cambiar el WiFi por consola

}  // namespace cloud
