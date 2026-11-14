#include "cloud.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_system.h>
#include <sys/time.h>

#include <atomic>

#include "alerts.h"
#include "calibration.h"
#include "config.h"
#include "diag.h"
#ifdef CROAK_VERIFY_TLS
#include "root_ca.h"
#endif
#include "secrets_include.h"
#include "settings.h"

namespace {

QueueHandle_t queue;
std::atomic<cloud::State> currentState{cloud::State::Disabled};
std::atomic<bool> reconnectRequested{false};

// Lecturas pendientes de subir (anillo en RAM). Se pierden si se reinicia sin internet.
Reading backlog[BACKLOG_SIZE];
uint8_t backlogHead = 0;  // la más vieja
uint8_t backlogCount = 0;

// Avisos pendientes de enviar.
constexpr uint8_t MAX_PENDING_EVENTS = 12;
alerts::Event pendingEvents[MAX_PENDING_EVENTS];
uint8_t pendingCount = 0;

String idToken;
uint32_t tokenExpiresAt = 0;  // millis()
uint32_t lastWifiAttempt = 0;
uint32_t lastConfigPoll = 0;
uint32_t lastStatusPush = 0;
uint32_t lastAuthFailure = 0;
bool timeConfigured = false;
Reading latest;
bool latestDirty = false;

bool firebaseConfigured() {
  return strlen(FIREBASE_API_KEY) > 0 && strlen(FIREBASE_DB_URL) > 0 && strlen(DEVICE_EMAIL) > 0;
}

bool telegramConfigured() { return strlen(TELEGRAM_BOT_TOKEN) > 0 && strlen(TELEGRAM_CHAT_ID) > 0; }

// --- HTTP ---------------------------------------------------------------------------------------
// Con CROAK_VERIFY_TLS (entorno esp32c3_tls) se verifica el certificado del servidor contra include/root_ca.h.
// Sin él, el tráfico va cifrado pero no se comprueba la identidad del servidor (modo del MVP).
int httpRequest(const char* method, const String& url, const String& body, String* response,
                const char* contentType = "application/json") {
  WiFiClientSecure client;
#ifdef CROAK_VERIFY_TLS
  client.setCACert(ROOT_CA_BUNDLE);
#else
  client.setInsecure();
#endif
  HTTPClient http;
  http.setTimeout(8000);
  if (!http.begin(client, url)) return -1;
  if (body.length()) http.addHeader("Content-Type", contentType);
  const int code = http.sendRequest(method, body);
  if (response) *response = http.getString();
  http.end();
  return code;
}

String dbUrl(const String& path) {
  return String(FIREBASE_DB_URL) + "/devices/" + DEVICE_ID + path + ".json?auth=" + idToken;
}

// --- Sesión de Firebase -------------------------------------------------------------------------
bool ensureAuth() {
  if (idToken.length() && (int32_t)(tokenExpiresAt - millis()) > 5 * 60 * 1000) return true;
  if (lastAuthFailure && millis() - lastAuthFailure < 30000) return false;

  JsonDocument req;
  req["email"] = DEVICE_EMAIL;
  req["password"] = DEVICE_PASSWORD;
  req["returnSecureToken"] = true;
  String body, resp;
  serializeJson(req, body);
  const int code = httpRequest(
      "POST", String("https://identitytoolkit.googleapis.com/v1/accounts:signInWithPassword?key=") + FIREBASE_API_KEY,
      body, &resp);
  JsonDocument doc;
  if (code != 200 || deserializeJson(doc, resp)) {
    Serial.printf("[cloud] inicio de sesión en Firebase falló (HTTP %d): %s\n", code, resp.substring(0, 160).c_str());
    lastAuthFailure = millis();
    idToken = "";
    return false;
  }
  idToken = doc["idToken"].as<String>();
  const uint32_t expiresIn = doc["expiresIn"].as<String>().toInt();
  tokenExpiresAt = millis() + (expiresIn ? expiresIn : 3600) * 1000UL;
  lastAuthFailure = 0;
  Serial.println("[cloud] sesión de Firebase iniciada");
  return true;
}

// --- JSON de una lectura ------------------------------------------------------------------------
float round2(float v) { return roundf(v * 100.0f) / 100.0f; }

void putChannel(JsonObject o, const Channel& c, const char* unit, const char* calLabel) {
  if (c.valid()) {
    o["value"] = round2(c.value);
  } else {
    o["value"] = nullptr;
  }
  o["unit"] = unit;
  o["sensor_v"] = round2(c.sensorV * 1000.0f) / 1000.0f;
  o["adc_mv"] = (int)roundf(c.adcMv);
  o["status"] = channelStatus(c);
  o["calibration"] = calLabel;
}

String readingJson(const Reading& r) {
  const Calibration& cal = calib::get();
  JsonDocument doc;
  if (r.epochMs > 0) {
    doc["ts"] = r.epochMs;
  } else {
    doc["ts"][".sv"] = "timestamp";  // hora del servidor si el dispositivo todavía no tiene reloj
  }
  doc["seq"] = r.seq;
  doc["uptime_s"] = r.uptimeS;
  putChannel(doc["ph"].to<JsonObject>(), r.ph, "pH", calib::phLabel());
  putChannel(doc["turbidity"].to<JsonObject>(), r.turbidity, "rel_pct", cal.turbCalibrated ? "agua_ref" : "fabrica");
  putChannel(doc["tds"].to<JsonObject>(), r.tds, "ppm", cal.tdsCalibrated ? "calibrado" : "fabrica");
  if (r.tempMeasured) {
    doc["temp_c"] = round2(r.tempC);
    doc["temp_source"] = "ds18b20";
  } else {
    doc["temp_c"] = nullptr;
    doc["temp_source"] = "assumed_25c";
  }
  doc["fw"] = CROAK_FW_VERSION;
  String out;
  serializeJson(doc, out);
  return out;
}

// --- Tareas de red ------------------------------------------------------------------------------
uint32_t wifiStartDelayMs = WIFI_START_DELAY_MS;

void ensureWifi() {
  if (reconnectRequested.exchange(false)) {
    WiFi.disconnect();
    lastWifiAttempt = 0;
  }
  if (WiFi.status() == WL_CONNECTED) return;
  const String ssid = settings::wifiSsid();
  if (!ssid.length()) {
    currentState = cloud::State::Disabled;
    return;
  }
  currentState = cloud::State::Connecting;
  // Al arrancar se espera unos segundos antes de encender el radio: si la fuente no aguanta el pico de
  // corriente y la placa se reinicia, así todavía se alcanza a escribir comandos en la consola.
  if (millis() < wifiStartDelayMs) return;
  if (lastWifiAttempt && millis() - lastWifiAttempt < 15000) return;
  lastWifiAttempt = millis();
  Serial.printf("[cloud] conectando a WiFi \"%s\"...\n", ssid.c_str());
  diag::reach(diag::WifiStarted);  // antes de encender el radio: si hay brownout, ocurre justo aquí
  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_TX_POWER);  // menos potencia = picos de corriente más bajos
  WiFi.setAutoReconnect(true);
  WiFi.begin(ssid.c_str(), settings::wifiPassword().c_str());
  WiFi.setTxPower(WIFI_TX_POWER);
}

void ensureTime() {
  if (timeConfigured) return;
  configTime(0, 0, "pool.ntp.org", "time.google.com");
  timeConfigured = true;
}

void backlogPush(const Reading& r) {
  if (backlogCount == BACKLOG_SIZE) {  // lleno: se descarta la más vieja
    backlogHead = (backlogHead + 1) % BACKLOG_SIZE;
    backlogCount--;
  }
  backlog[(backlogHead + backlogCount) % BACKLOG_SIZE] = r;
  backlogCount++;
}

bool flushBacklog() {
  while (backlogCount) {
    const Reading& r = backlog[backlogHead];
    const int code = httpRequest("POST", dbUrl("/readings"), readingJson(r), nullptr);
    if (code != 200) {
      Serial.printf("[cloud] no se pudo subir la lectura #%lu (HTTP %d); %u pendientes\n", (unsigned long)r.seq, code,
                    backlogCount);
      if (code == 401) idToken = "";
      return false;
    }
    backlogHead = (backlogHead + 1) % BACKLOG_SIZE;
    backlogCount--;
  }
  return true;
}

void pushLatest() {
  if (!latestDirty) return;
  if (httpRequest("PUT", dbUrl("/latest"), readingJson(latest), nullptr) == 200) latestDirty = false;
}

void pushStatus() {
  if (millis() - lastStatusPush < STATUS_PUSH_MS) return;
  lastStatusPush = millis();
  JsonDocument doc;
  doc["online"] = true;
  doc["last_seen"][".sv"] = "timestamp";
  doc["rssi"] = WiFi.RSSI();
  doc["ip"] = WiFi.localIP().toString();
  doc["fw"] = CROAK_FW_VERSION;
  doc["uptime_s"] = millis() / 1000;
  doc["interval_s"] = settings::intervalS();
  doc["pending_readings"] = backlogCount;
  doc["alerts_active"] = alerts::anyActive();
  String body;
  serializeJson(doc, body);
  httpRequest("PATCH", dbUrl("/status"), body, nullptr);
}

// Configuración que escribe la app: {"interval_s": 10, "thresholds": {"ph_min": 6.5, ...}}
void pollConfig() {
  if (lastConfigPoll && millis() - lastConfigPoll < CONFIG_POLL_MS) return;
  lastConfigPoll = millis();
  String resp;
  if (httpRequest("GET", dbUrl("/config"), "", &resp) != 200) return;
  JsonDocument doc;
  if (deserializeJson(doc, resp) || doc.isNull()) return;
  if (doc["interval_s"].is<uint32_t>()) settings::setIntervalS(doc["interval_s"].as<uint32_t>(), false);
  JsonObject th = doc["thresholds"];
  if (!th.isNull()) {
    alerts::Thresholds t = alerts::thresholds();
    t.phMin = th["ph_min"] | t.phMin;
    t.phMax = th["ph_max"] | t.phMax;
    t.tdsMax = th["tds_max"] | t.tdsMax;
    t.turbidityMax = th["turbidity_max"] | t.turbidityMax;
    t.persist = th["persist"] | t.persist;
    alerts::setThresholds(t);
  }
}

bool sendTelegram(const char* text) {
  if (!telegramConfigured()) return true;
  JsonDocument doc;
  doc["chat_id"] = TELEGRAM_CHAT_ID;
  doc["text"] = text;
  String body;
  serializeJson(doc, body);
  const int code =
      httpRequest("POST", String("https://api.telegram.org/bot") + TELEGRAM_BOT_TOKEN + "/sendMessage", body, nullptr);
  return code == 200;
}

void flushEvents() {
  while (pendingCount) {
    const alerts::Event& e = pendingEvents[0];
    JsonDocument doc;
    doc["ts"][".sv"] = "timestamp";
    doc["param"] = e.param;
    doc["active"] = e.active;
    if (isnan(e.value)) {
      doc["value"] = nullptr;
    } else {
      doc["value"] = round2(e.value);
    }
    doc["message"] = e.message;
    String body;
    serializeJson(doc, body);
    if (httpRequest("POST", dbUrl("/alerts"), body, nullptr) != 200) return;
    String text = String(e.active ? "Croak - Alerta: " : "Croak - Normalizado: ") + e.message;
    sendTelegram(text.c_str());
    memmove(pendingEvents, pendingEvents + 1, sizeof(alerts::Event) * (pendingCount - 1));
    pendingCount--;
  }
}

void queueEvents(const Reading& r) {
  alerts::Event events[6];
  const uint8_t n = alerts::evaluate(r, events, 6);
  for (uint8_t i = 0; i < n; i++) {
    Serial.printf("[alerta] %s\n", events[i].message);
    if (pendingCount < MAX_PENDING_EVENTS) pendingEvents[pendingCount++] = events[i];
  }
}

void networkTask(void*) {
  for (;;) {
    ensureWifi();

    Reading r;
    if (xQueueReceive(queue, &r, pdMS_TO_TICKS(500)) == pdTRUE) {
      queueEvents(r);  // las alertas se evalúan aunque no haya internet (LED y consola)
      if (firebaseConfigured()) {
        backlogPush(r);
        latest = r;
        latestDirty = true;
      }
    }

    if (WiFi.status() != WL_CONNECTED) continue;
    diag::reach(diag::WifiConnected);
    if (!firebaseConfigured()) continue;
    ensureTime();
#ifdef CROAK_VERIFY_TLS
    if (!cloud::epochMs()) continue;  // sin hora válida no se pueden verificar las fechas del certificado
#endif
    if (!ensureAuth()) {
      currentState = cloud::State::Error;
      continue;
    }
    const bool ok = flushBacklog();
    if (ok) pushLatest();
    flushEvents();
    pollConfig();
    pushStatus();
    currentState = ok ? cloud::State::Online : cloud::State::Error;
    if (ok) diag::reach(diag::CloudOk);
  }
}

}  // namespace

namespace cloud {

void begin() {
  queue = xQueueCreate(8, sizeof(Reading));
  WiFi.onEvent(
      [](WiFiEvent_t, WiFiEventInfo_t info) {
        const uint8_t reason = info.wifi_sta_disconnected.reason;
        Serial.printf("[cloud] WiFi desconectado, motivo %u\n", reason);
        diag::wifiDisconnected(reason);
      },
      ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  if (esp_reset_reason() == ESP_RST_BROWNOUT) {
    // La fuente no aguantó el pico del WiFi. Se da tiempo para usar la consola antes del siguiente intento.
    wifiStartDelayMs = WIFI_BROWNOUT_DELAY_MS;
    Serial.printf(
        "[cloud] La placa se reinició por falta de voltaje al encender el WiFi (brownout).\n"
        "        Usa otro cable o un cargador de pared. El WiFi esperará %lu s; mientras, la consola funciona.\n",
        (unsigned long)(WIFI_BROWNOUT_DELAY_MS / 1000));
  }
  if (!firebaseConfigured()) {
    Serial.println("[cloud] Firebase sin configurar (include/secrets.h): solo se mide y se muestra por serial.");
  }
  xTaskCreatePinnedToCore(networkTask, "cloud", 12288, nullptr, 1, nullptr, 0);
}

bool submit(const Reading& r) {
  if (xQueueSend(queue, &r, 0) == pdTRUE) return true;
  Reading dropped;
  xQueueReceive(queue, &dropped, 0);
  return xQueueSend(queue, &r, 0) == pdTRUE;
}

State state() { return currentState; }

const char* stateLabel() {
  switch (currentState.load()) {
    case State::Online: return "en linea";
    case State::Connecting: return "conectando";
    case State::Error: return "error de red/Firebase";
    default: return "sin configurar";
  }
}

int64_t epochMs() {
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  if (tv.tv_sec < 1700000000) return 0;
  return (int64_t)tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

void requestReconnect() { reconnectRequested = true; }

}  // namespace cloud
