# Cambios

## 0.2.0 (14 de noviembre de 2026)

- Placas: ESP32-C3 SuperMini como placa del prototipo (`esp32c3`, predeterminada), ESP32 clásico (`esp32dev`) y ESP32-S3 (`esp32s3`), con pines y divisores por placa en `include/config.h`.
- WiFi: acepta el nombre de la red y la contraseña con o sin comillas; `wifi borrar`; potencia de transmisión reducida (8.5 dBm en la C3, 11 dBm en las demás); espera 5 s al arrancar y 60 s después de un reinicio por falta de voltaje, para poder usar la consola.
- Diagnóstico: comando `diag` con la causa de reinicio y la etapa alcanzada en los últimos 12 arranques, guardado en la flash. `estado` indica si hay contraseña guardada.
- LED de estado de un color (ESP32 clásico y C3).
- TLS: verificación opcional de certificados de los servidores (`esp32c3_tls`, raíces en `include/root_ca.h`), apagada por defecto hasta probarla en la placa.
- Compilación opcional sin detector de brownout (`esp32dev_sin_brownout`), solo para diagnóstico.
- Firebase: reglas por dueño (`devices/<id>/members`), registro de mantenimiento por los miembros y borrado del historial (solo borrar).

## 0.1.0 (13 de noviembre de 2026)

- Primera versión: medición por turnos de pH, turbidez y TDS, calibración en NVS, alertas con persistencia, envío a Firebase con respaldo sin conexión, Telegram y consola serie.
