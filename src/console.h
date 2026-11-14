// Consola por el monitor serial (115200 baudios). Escribe "ayuda" para ver los comandos.
#pragma once

namespace console {

void begin();
void poll();  // llamar en cada vuelta de loop()

}  // namespace console
