// Configuración de hardware de Croak (ESP32 clásico o ESP32-S3; se elige al compilar).
// Todo lo que depende del circuito físico vive aquí: si cambian un pin o una resistencia, solo se toca este archivo.
#pragma once

#include <Arduino.h>

#define CROAK_FW_VERSION "0.1.0"

// --- Pines --------------------------------------------------------------------------------------
// Solo el ADC1 funciona con el WiFi encendido, así que las tres señales analógicas van a pines del ADC1.
#if CONFIG_IDF_TARGET_ESP32S3
// ESP32-S3: ADC1 = GPIO 1–10. No usar GPIO 0, 3, 45 ni 46 (arranque), 19 y 20 (USB), ni 26–37 (flash/PSRAM).
constexpr uint8_t PIN_PH = 4;         // PO del módulo PH-4502C, a través del divisor
constexpr uint8_t PIN_TURBIDITY = 5;  // salida analógica del SEN0189, a través del divisor
constexpr uint8_t PIN_TDS = 6;        // salida analógica del SEN0244 (máx. 2.3 V, va directo)
constexpr uint8_t PIN_TDS_POWER = 7;  // alimenta el SEN0244 (3–6 mA): se enciende solo para medir TDS
constexpr uint8_t PIN_ONEWIRE = 8;    // DS18B20 opcional (resistencia de ~4.7 kΩ a 3.3 V)
#elif CONFIG_IDF_TARGET_ESP32C3
// ESP32-C3 SuperMini: ADC1 = GPIO 0–4 (GPIO 5 es ADC2 y no sirve con WiFi). No usar GPIO 2, 8 y 9 para
// sensores (pines de arranque) ni 18/19 (USB). El ADC del C3 solo lee bien hasta ~2.5 V.
constexpr uint8_t PIN_PH = 3;          // PO del módulo PH-4502C, a través del divisor
constexpr uint8_t PIN_TURBIDITY = 4;   // salida analógica del SEN0189, a través del divisor
constexpr uint8_t PIN_TDS = 1;         // salida analógica del SEN0244 (máx. 2.3 V, va directo)
constexpr uint8_t PIN_TDS_POWER = 10;  // alimenta el SEN0244 (3–6 mA): se enciende solo para medir TDS
constexpr uint8_t PIN_ONEWIRE = 7;     // DS18B20 opcional (resistencia de ~4.7 kΩ a 3.3 V)
constexpr uint8_t PIN_STATUS_LED = 8;  // LED azul de la placa (enciende con LOW)
#define STATUS_LED_ACTIVE_LOW 1
#else
// ESP32 clásico (DevKit V1): ADC1 = GPIO 32–39. GPIO 34–39 son solo entrada, ideales para sensores.
// No usar GPIO 6–11 (memoria flash), ni 0, 2, 12 o 15 para sensores (pines de arranque).
constexpr uint8_t PIN_PH = 34;         // D34. PO del módulo PH-4502C, a través del divisor
constexpr uint8_t PIN_TURBIDITY = 35;  // D35. Salida analógica del SEN0189, a través del divisor
constexpr uint8_t PIN_TDS = 32;        // D32. Salida analógica del SEN0244 (máx. 2.3 V, va directo)
constexpr uint8_t PIN_TDS_POWER = 25;  // D25. Alimenta el SEN0244 (3–6 mA): se enciende solo para medir TDS
constexpr uint8_t PIN_ONEWIRE = 4;     // D4. DS18B20 opcional (resistencia de ~4.7 kΩ a 3.3 V)
constexpr uint8_t PIN_STATUS_LED = 2;  // LED azul de la placa
#endif

// --- Divisores de voltaje -----------------------------------------------------------------------
// Relación = R_abajo / (R_arriba + R_abajo). El firmware divide entre esta relación para recuperar
// el voltaje real del sensor. Si cambian resistencias, actualicen estos valores.
#if CONFIG_IDF_TARGET_ESP32C3
// El ADC del C3 llega a ~2.5 V: divisores a la mitad. pH: PO va de ~1.2 a ~3.8 V → 0.6–1.9 V.
constexpr float PH_DIVIDER = 10.0f / (10.0f + 10.0f);         // 10k arriba, 10k abajo
constexpr float TURBIDITY_DIVIDER = 10.0f / (10.0f + 10.0f);  // 10k arriba, 10k abajo → 4.5 V = 2.25 V
#else
constexpr float PH_DIVIDER = 22.0f / (15.0f + 22.0f);         // 15k arriba, 22k abajo → 5.0 V = 2.97 V
constexpr float TURBIDITY_DIVIDER = 39.0f / (22.0f + 39.0f);  // 22k arriba, 39k abajo → 4.5 V = 2.88 V
#endif
constexpr float TDS_DIVIDER = 1.0f;                           // sin divisor

// --- Adquisición --------------------------------------------------------------------------------
constexpr uint16_t ADC_SAMPLES = 64;          // muestras por lectura; se promedia la mitad central
constexpr uint16_t ADC_SAMPLE_GAP_US = 1500;  // separación entre muestras
#if CONFIG_IDF_TARGET_ESP32C3
constexpr float ADC_SATURATION_MV = 2450.0f;  // por encima: lectura saturada (el ADC del C3 llega a ~2.5 V)
#else
constexpr float ADC_SATURATION_MV = 3000.0f;  // por encima: lectura saturada (el ADC llega a ~3.1 V con 11 dB)
#endif
constexpr float ADC_NO_SIGNAL_MV = 15.0f;     // por debajo: sensor desconectado o sin alimentación
constexpr uint32_t TDS_SETTLE_MS = 1000;      // espera tras encender el TDS antes de medirlo
constexpr float ASSUMED_TEMP_C = 25.0f;       // se usa si no hay DS18B20 conectado

// --- Intervalos ---------------------------------------------------------------------------------
constexpr uint32_t DEFAULT_INTERVAL_S = 10;  // cada cuánto se mide (la app puede cambiarlo)
constexpr uint32_t MIN_INTERVAL_S = 5;
constexpr uint32_t MAX_INTERVAL_S = 3600;
constexpr uint32_t CONFIG_POLL_MS = 30000;   // cada cuánto se lee la configuración de Firebase
constexpr uint32_t STATUS_PUSH_MS = 30000;   // cada cuánto se publica el estado del dispositivo
constexpr uint8_t BACKLOG_SIZE = 60;
constexpr uint32_t WIFI_START_DELAY_MS = 5000;      // espera al arrancar antes de encender el WiFi
constexpr uint32_t WIFI_BROWNOUT_DELAY_MS = 60000;  // espera si el arranque anterior fue por brownout

// Potencia del WiFi. La máxima (19.5 dBm) provoca picos de corriente que algunos puertos USB no aguantan
// ("Brownout detector was triggered"). 11 dBm alcanza de sobra para un módem o hotspot en la misma casa.
// En el ESP32-C3 SuperMini la antena es pequeña y suele conectarse mejor con 8.5 dBm.
#if CONFIG_IDF_TARGET_ESP32C3
#define WIFI_TX_POWER WIFI_POWER_8_5dBm
#else
#define WIFI_TX_POWER WIFI_POWER_11dBm
#endif         // lecturas que se guardan en RAM si no hay internet

// --- Valores de fábrica para alertas (la app los puede cambiar) ---------------------------------
// Son intervalos de referencia para avisar, no límites sanitarios oficiales.
constexpr float DEFAULT_PH_MIN = 6.5f;
constexpr float DEFAULT_PH_MAX = 8.5f;
constexpr float DEFAULT_TDS_MAX = 1000.0f;
constexpr float DEFAULT_TURBIDITY_MAX = 20.0f;  // índice relativo, % respecto del agua de referencia
constexpr uint8_t DEFAULT_PERSIST = 3;          // lecturas seguidas fuera de rango antes de avisar
