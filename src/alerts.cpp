#include "alerts.h"

#include <atomic>

#include "config.h"

namespace {

alerts::Thresholds th{DEFAULT_PH_MIN, DEFAULT_PH_MAX, DEFAULT_TDS_MAX, DEFAULT_TURBIDITY_MAX, DEFAULT_PERSIST};
portMUX_TYPE thMux = portMUX_INITIALIZER_UNLOCKED;

struct RuleState {
  uint8_t outCount = 0;
  uint8_t inCount = 0;
  bool active = false;
};

enum Rule { R_PH, R_TDS, R_TURB, R_SENSOR_PH, R_SENSOR_TDS, R_SENSOR_TURB, R_COUNT };
RuleState state[R_COUNT];
std::atomic<bool> active{false};

// Aplica la persistencia: devuelve true si la regla cambió de estado en esta lectura.
bool step(RuleState& s, bool outOfRange, uint8_t persist) {
  if (outOfRange) {
    s.inCount = 0;
    if (!s.active && ++s.outCount >= persist) {
      s.active = true;
      return true;
    }
  } else {
    s.outCount = 0;
    if (s.active && ++s.inCount >= persist) {
      s.active = false;
      return true;
    }
  }
  return false;
}

void emit(alerts::Event* out, uint8_t& n, uint8_t max, const char* param, bool isActive, float value,
          const String& msg) {
  if (n >= max) return;
  alerts::Event& e = out[n++];
  strlcpy(e.param, param, sizeof(e.param));
  e.active = isActive;
  e.value = value;
  strlcpy(e.message, msg.c_str(), sizeof(e.message));
}

}  // namespace

namespace alerts {

void begin() {}

Thresholds thresholds() {
  portENTER_CRITICAL(&thMux);
  Thresholds t = th;
  portEXIT_CRITICAL(&thMux);
  return t;
}

void setThresholds(const Thresholds& t) {
  portENTER_CRITICAL(&thMux);
  th = t;
  if (th.persist < 1) th.persist = 1;
  portEXIT_CRITICAL(&thMux);
}

uint8_t evaluate(const Reading& r, Event* out, uint8_t max) {
  const Thresholds t = thresholds();
  uint8_t n = 0;

  // Fallas de sensor: lectura saturada o sin señal.
  struct SensorRule { Rule rule; const Channel& ch; const char* param; const char* name; };
  const SensorRule sensorsRules[] = {
      {R_SENSOR_PH, r.ph, "sensor_ph", "pH"},
      {R_SENSOR_TDS, r.tds, "sensor_tds", "TDS"},
      {R_SENSOR_TURB, r.turbidity, "sensor_turbidity", "turbidez"},
  };
  for (const auto& sr : sensorsRules) {
    if (step(state[sr.rule], !sr.ch.valid(), t.persist)) {
      const bool on = state[sr.rule].active;
      emit(out, n, max, sr.param, on, NAN,
           on ? String("El sensor de ") + sr.name + " no está entregando una lectura válida (" + channelStatus(sr.ch) +
                    "). Requiere revisión."
              : String("El sensor de ") + sr.name + " volvió a entregar lecturas válidas.");
    }
  }

  // Rangos configurados. Solo se evalúan con lecturas válidas.
  if (r.ph.valid() && step(state[R_PH], r.ph.value < t.phMin || r.ph.value > t.phMax, t.persist)) {
    const bool on = state[R_PH].active;
    emit(out, n, max, "ph", on, r.ph.value,
         on ? "pH " + String(r.ph.value, 2) + " fuera del intervalo configurado (" + String(t.phMin, 1) + "–" +
                  String(t.phMax, 1) + "). Se recomienda revisar."
            : "pH de vuelta en el intervalo configurado (" + String(r.ph.value, 2) + ").");
  }
  if (r.tds.valid() && step(state[R_TDS], r.tds.value > t.tdsMax, t.persist)) {
    const bool on = state[R_TDS].active;
    emit(out, n, max, "tds", on, r.tds.value,
         on ? "TDS estimado de " + String(r.tds.value, 0) + " ppm, arriba del máximo configurado (" +
                  String(t.tdsMax, 0) + " ppm). Se recomienda revisar."
            : "TDS de vuelta bajo el máximo configurado (" + String(r.tds.value, 0) + " ppm).");
  }
  if (r.turbidity.valid() && step(state[R_TURB], r.turbidity.value > t.turbidityMax, t.persist)) {
    const bool on = state[R_TURB].active;
    emit(out, n, max, "turbidity", on, r.turbidity.value,
         on ? "Turbidez relativa de " + String(r.turbidity.value, 1) + " %, arriba del máximo configurado (" +
                  String(t.turbidityMax, 0) + " %). Se recomienda revisar."
            : "Turbidez de vuelta bajo el máximo configurado (" + String(r.turbidity.value, 1) + " %).");
  }

  bool any = false;
  for (const auto& s : state) any |= s.active;
  active = any;
  return n;
}

bool anyActive() { return active; }

}  // namespace alerts
