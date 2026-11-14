// Copia este archivo como include/secrets.h y llena tus datos. secrets.h no se sube a git.
// Si secrets.h no existe, el firmware compila con estos valores vacíos y solo trabaja por serial.
#pragma once

// WiFi (también se puede configurar por serial con los comandos "wifi ssid" y "wifi pass").
#define WIFI_SSID ""
#define WIFI_PASSWORD ""

// Firebase: Configuración del proyecto → General → "Clave de API web".
#define FIREBASE_API_KEY ""
// Realtime Database → URL que aparece arriba de los datos, sin "/" al final.
#define FIREBASE_DB_URL ""  // ej. "https://mi-proyecto-default-rtdb.firebaseio.com"

// Identidad del dispositivo. Crea en Authentication un usuario de correo/contraseña cuyo correo
// empiece con DEVICE_ID + "@" (no se envía ningún correo; solo lo usan las reglas de la base).
#define DEVICE_ID "croak-01"
#define DEVICE_EMAIL ""     // ej. "croak-01@example.com"
#define DEVICE_PASSWORD ""

// Alertas por Telegram (opcional). Crea un bot con @BotFather y obtén tu chat_id.
#define TELEGRAM_BOT_TOKEN ""
#define TELEGRAM_CHAT_ID ""
