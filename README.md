# Croak — firmware

Firmware del prototipo de Croak para **ESP32-C3 SuperMini** (la placa del prototipo), **ESP32 clásico** (DevKit V1) o **ESP32-S3**. Mide pH, turbidez y TDS, sube las lecturas a Firebase Realtime Database y avisa por Telegram cuando un valor sale del intervalo configurado.

> Croak es un monitor de indicadores, no un laboratorio. pH, turbidez y TDS no bastan para decir que el agua es potable.

## Qué hace

- **Mide por turnos.** Primero lee pH y turbidez con el sensor TDS apagado, y después enciende el TDS desde un GPIO para leerlo solo. Así su señal alterna no altera la lectura del electrodo de pH.
- **Filtra cada lectura.** Toma 64 muestras, descarta el 25 % más alto y el 25 % más bajo y promedia el resto.
- **Nunca convierte una lectura inválida en "agua bien".** Una lectura saturada o sin señal se marca así y se envía como `null`.
- **Envía datos crudos y valor interpretado** (voltaje, mV del ADC, valor y estado de calibración), para poder recalibrar después.
- **Calibra desde la consola serial** y guarda la calibración en la memoria del ESP32, así que sobrevive reinicios.
- **Usa un DS18B20 si está conectado** para compensar pH y TDS. Si no, compensa a 25 °C y lo indica en cada lectura.
- **Toma la configuración de la app.** El intervalo y los umbrales se leen de Firebase cada 30 s.
- **Evita falsas alarmas.** Solo avisa tras 3 lecturas seguidas fuera de rango, y lo mismo para volver a la normalidad.
- **Guarda hasta 60 lecturas en RAM** si no hay internet y las sube al reconectar.
- **Usa el LED RGB de la placa:** verde = en línea, azul = conectando, morado = sin internet, amarillo = un sensor sin señal, rojo = alerta activa.

## Conexiones

| Señal | ESP32-C3 SuperMini (prototipo) | ESP32 clásico | ESP32-S3 | Notas |
|---|---|---|---|---|
| pH (PO del PH-4502C) | GPIO 3 | GPIO 34 (D34) | GPIO 4 | Divisor: en C3 **10 kΩ / 10 kΩ**; en los demás **15 kΩ** de PO al pin y **22 kΩ** del pin a GND. 100 nF del pin a GND opcional |
| Turbidez (A del SEN0189) | GPIO 4 | GPIO 35 (D35) | GPIO 5 | Divisor: en C3 **10 kΩ / 10 kΩ**; en los demás **22 kΩ** arriba y **39 kΩ** abajo |
| TDS (A del SEN0244) | GPIO 1 | GPIO 32 (D32) | GPIO 6 | Directo (máx. 2.3 V) |
| Alimentación del TDS (+) | GPIO 10 | GPIO 25 (D25) | GPIO 7 | El módulo consume 3–6 mA; el GPIO lo enciende solo al medir |
| DS18B20 (datos), opcional | GPIO 7 | GPIO 4 (D4) | GPIO 8 | Resistencia de ~4.7 kΩ a 3.3 V |
| PH-4502C y SEN0189 (V+) | 5V | VIN | 5V | 5 V del USB. **Nunca** a 3.3 V ni a un GPIO |
| Todas las tierras | GND | GND | GND | GND común entre la fuente, los módulos y el ESP32 |

En la C3 SuperMini la antena cerámica es sensible: no pases cables ni pongas pines cerca de ella (sobre todo en GPIO 20 y 21) y, si hay desconexiones, agrega un capacitor de 10–100 µF entre 5V y GND junto a la placa. El firmware ya baja la potencia del WiFi a 8.5 dBm, que es el arreglo más reportado. Para verificar los certificados TLS de Firebase y Telegram (en lugar de solo cifrar), compila con `-e esp32c3_tls`; los certificados raíz están en `include/root_ca.h`. Pruébalo con la placa antes de usarlo en una demo. El ADC del ESP32-C3 solo lee bien hasta ~2.5 V: por eso sus divisores son a la mitad. En el C3 no uses GPIO 2, 8 y 9 para sensores (pines de arranque); su LED azul está en GPIO 8. En el ESP32 clásico no conectes nada a GPIO 6–11 (son de la memoria flash) y evita GPIO 0, 2, 12 y 15 para sensores (pines de arranque). Todas solo se conectan a WiFi de **2.4 GHz**, en los canales 1 a 11.

LED de estado del ESP32-C3 y del ESP32 clásico (LED azul de la placa, si lo tiene): fijo = en línea; parpadeo lento = conectando; destello cada 2 s = sin internet; parpadeo rápido = alerta activa. En el ESP32-S3 se usa el LED RGB.

Antes de conectar el ESP32, mide con el multímetro el voltaje que llega a cada pin: **no debe pasar de 3.0 V**. No uses diodos Zener en las entradas: empiezan a conducir antes de 3.3 V y deforman la lectura.

`pio run` compila para el ESP32-C3 (aparece como `/dev/ttyACM0`); para el ESP32 clásico agrega `-e esp32dev` y para el S3 `-e esp32s3`. Si la placa se reinicia con `Brownout detector was triggered` al encender el WiFi, la alimentación de la placa no aguanta el pico: el comando `diag` muestra la causa de cada reinicio. Si cambias un pin o una resistencia, edita solo `include/config.h`.

## Instalación

1. Instala PlatformIO, ya sea la extensión de VS Code o `pip install platformio`.
2. Copia `include/secrets.example.h` como `include/secrets.h` y llénalo. Sin ese archivo el firmware igual compila y funciona por serial.
3. Conecta la placa por USB. En el ESP32-S3, usa el puerto marcado **COM** o **UART**. Si `pio` no se encuentra, la extensión de VS Code lo instaló en `~/.platformio/penv/bin/pio`.
4. Compila y carga:

   ```bash
   pio run -t upload
   ```

5. Abre el monitor:

   ```bash
   pio device monitor
   ```

6. Escribe `ayuda`.

## Firebase (plan gratuito)

Proyecto: **croak-monitor**. La base de datos es `https://croak-monitor-default-rtdb.firebaseio.com` y el usuario del dispositivo `croak-01@example.com` ya existe. Sus datos están en `include/secrets.h`, que no se sube a git: pídelo a quien tenga la copia, o crea otro usuario. Las reglas se publican con `firebase deploy --only database,auth` desde esta carpeta.

Para un proyecto nuevo:

1. En tu proyecto, crea una **Realtime Database**.
2. En **Authentication**, activa el método **Correo/contraseña**. Lo usan el dispositivo y las cuentas de la app.
3. Crea un usuario para el dispositivo, por ejemplo `croak-01@example.com`. No se envía ningún correo; solo importa que empiece con el `DEVICE_ID` seguido de `@`.
4. Publica las reglas de `firebase/database.rules.json`. Solo el dispositivo escribe sus lecturas, y solo las cuentas vinculadas a ese dispositivo (`devices/<id>/members/<uid>`) pueden leerlas y cambiar la configuración. Para vincular una cuenta, usa `scripts/dar-acceso.sh` del repo [app_croak](https://github.com/Fernandox89/app_croak).

Estructura de datos:

```text
devices/croak-01/
  latest      última lectura (la pantalla "En vivo" escucha aquí)
  readings/   historial (push IDs ordenados por tiempo, campo ts en ms)
  alerts/     eventos de alerta y de normalización
  status      online, rssi, ip, fw, uptime_s, last_seen, alerts_active
  config      lo escribe la app: { interval_s, thresholds: { ph_min, ph_max, tds_max, turbidity_max, persist } }
  members/    cuentas con acceso: { <uid>: true } (solo desde la consola o scripts/dar-acceso.sh)
users/<uid>/devices/   dispositivos de cada cuenta: { croak-01: true }
```

Ejemplo de lectura:

```json
{
  "ts": 1763060000000, "seq": 42, "uptime_s": 420, "fw": "0.1.0",
  "ph":        { "value": 7.12, "unit": "pH",      "sensor_v": 2.479, "adc_mv": 1474, "status": "ok", "calibration": "1 punto" },
  "turbidity": { "value": 3.4,  "unit": "rel_pct", "sensor_v": 4.057, "adc_mv": 2594, "status": "ok", "calibration": "agua_ref" },
  "tds":       { "value": 215,  "unit": "ppm",     "sensor_v": 0.401, "adc_mv": 401,  "status": "ok", "calibration": "fabrica" },
  "temp_c": null, "temp_source": "assumed_25c"
}
```

La turbidez es un **índice relativo** (0 = igual al agua de referencia), no NTU: el SEN0189 no está calibrado contra patrones.

## Calibración sin soluciones buffer

Mientras consiguen buffers de pH 4 y 7 (sobres de pocos pesos), se puede hacer una calibración **aproximada**. Hay que presentarla como tal.

**pH, punto de pH 7 sin solución.** Un electrodo ideal en pH 7 da 0 mV, igual que un corto en la entrada.
1. Desconecta el electrodo y une el centro del conector BNC con su carcasa (un clip sirve).
2. Gira el potenciómetro de offset del módulo (normalmente el que está junto al BNC; si el voltaje no cambia, es el otro) hasta que `leer` muestre unos **2.50 V**.
3. Escribe `cal ph7corto` y reconecta el electrodo.

Esto no corrige el pequeño offset propio del electrodo, que suele andar en ±0.5 pH.

**pH, comprobación con bicarbonato.** Una solución de bicarbonato de sodio en agua queda cerca de **pH 8.3** casi sin importar la concentración.
1. Disuelve una cucharadita en un vaso de agua, enjuaga el electrodo y sumérgelo.
2. Espera 1–2 minutos a que se estabilice.
3. Si la lectura está lejos de 8.3, ejecuta `cal ph 8.3`. Ese es el segundo punto.

Con buffers reales: `cal ph 7` en el buffer 7 y luego `cal ph 4` en el buffer 4.

**Turbidez.** Con el sensor en agua limpia (purificada de garrafón), ejecuta `cal turb limpia`.

**TDS.** Sin solución de referencia, déjalo en `fabrica`: usa la fórmula de DFRobot y su precisión publicada es de ±10 %. Con un medidor TDS de referencia, ejecuta `cal tds <ppm que marca el medidor>` con ambas sondas en la misma agua.

## Guion para el video del MVP

Sensores en vasos o en la carcasa con agua por gravedad, ESP32 en línea y la app o la consola de Firebase en pantalla.

1. **Agua de garrafón:** lecturas estables, LED verde y todo dentro del intervalo.
2. **Turbidez:** agrega una pizca de tierra o unas gotas de leche. El índice de turbidez sube, y tras 3 lecturas llega la alerta (LED rojo y Telegram).
3. **TDS:** agrega sal poco a poco. El TDS sube en vivo.
4. **pH:** agrega vinagre (baja) o bicarbonato (sube). El pH se mueve y sale del intervalo.
5. **Regreso:** vuelve al agua limpia y llega el aviso de normalización.
6. **Honestidad:** muestra el campo `calibration` y di en el video que la calibración es aproximada.

Para que la demo responda rápido, el intervalo por defecto es de 10 s. En uso real, sube el intervalo con `intervalo 300` o desde la app.

## Pendientes conocidos

- **TLS sin verificar el certificado** del servidor (el tráfico sí va cifrado). Antes del piloto hay que cargar el certificado raíz de Google Trust Services.
- **El WiFi se configura por serial.** Para usuarios finales hará falta un portal de configuración.
- **No hay actualización inalámbrica (OTA).**
- **Telegram necesita Firebase configurado,** porque las alertas se envían en el mismo ciclo.
- **El experimento de interferencia está pendiente:** comparar el pH con la sonda TDS apagada dentro del agua contra el pH con la sonda TDS fuera del agua.
