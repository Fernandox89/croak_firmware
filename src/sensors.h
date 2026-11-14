// Adquisición de los sensores. Mide por turnos: pH y turbidez con el TDS apagado, y luego el TDS solo,
// porque la señal alterna del SEN0244 interfiere con el electrodo de pH si ambos están en la misma agua.
#pragma once

#include "reading.h"

namespace sensors {

void begin();
Reading measure();  // tarda ~1.5 s (incluye la espera de estabilización del TDS)
bool hasTemperatureSensor();

}  // namespace sensors
