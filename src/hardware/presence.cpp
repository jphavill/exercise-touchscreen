#include "presence.h"

#include <Arduino.h>

#include "../config/config.h"

static constexpr uint32_t kPresenceDebounceMs = 120;
static constexpr bool kPresenceActiveHigh = true;
static bool g_rawPresenceHigh = false;
static bool g_debouncedPresenceHigh = false;
static uint32_t g_rawTransitionMs = 0;

static bool detected_from_line_level(bool rawHigh) {
  return kPresenceActiveHigh ? rawHigh : !rawHigh;
}

static const char* line_level_name(bool high) {
  return high ? "HIGH" : "LOW";
}

static const char* detected_name(bool detected) {
  return detected ? "PRESENT" : "CLEAR";
}

void presence_init() {
  pinMode(PRESENCE_PIN, INPUT_PULLDOWN);

  g_rawPresenceHigh = (digitalRead(PRESENCE_PIN) == HIGH);
  g_debouncedPresenceHigh = g_rawPresenceHigh;
  g_rawTransitionMs = millis();

  Serial.printf("[PRESENCE] init pin=%d mode=INPUT_PULLDOWN active=%s raw=%s debounced=%s debounce_ms=%lu\n",
                PRESENCE_PIN,
                kPresenceActiveHigh ? "HIGH" : "LOW",
                line_level_name(g_rawPresenceHigh),
                detected_name(detected_from_line_level(g_debouncedPresenceHigh)),
                static_cast<unsigned long>(kPresenceDebounceMs));
}

bool presence_detected() {
  const bool rawHigh = (digitalRead(PRESENCE_PIN) == HIGH);
  const uint32_t now = millis();

  if (rawHigh != g_rawPresenceHigh) {
    g_rawPresenceHigh = rawHigh;
    g_rawTransitionMs = now;
    Serial.printf("[PRESENCE] raw -> %s detected_after_debounce=%s at=%lu ms\n",
                  line_level_name(g_rawPresenceHigh),
                  detected_name(detected_from_line_level(g_rawPresenceHigh)),
                  static_cast<unsigned long>(now));
  }

  // Accept a presence state only after it has remained stable for 120 ms.
  if ((now - g_rawTransitionMs) >= kPresenceDebounceMs &&
      g_debouncedPresenceHigh != g_rawPresenceHigh) {
    g_debouncedPresenceHigh = g_rawPresenceHigh;
    Serial.printf("[PRESENCE] debounced -> %s raw=%s stable_ms=%lu at=%lu ms\n",
                  detected_name(detected_from_line_level(g_debouncedPresenceHigh)),
                  line_level_name(g_debouncedPresenceHigh),
                  static_cast<unsigned long>(now - g_rawTransitionMs),
                  static_cast<unsigned long>(now));
  }

  return detected_from_line_level(g_debouncedPresenceHigh);
}

bool presence_raw_high() {
  return g_rawPresenceHigh;
}

bool presence_debounced_high() {
  return g_debouncedPresenceHigh;
}
