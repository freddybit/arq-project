#include "indicators.h"
#include "config.h"
#include <Arduino.h>

namespace {

void writeBuzzer(bool on) {
  const uint8_t level = (on == Config::BUZZER_ACTIVE_HIGH) ? HIGH : LOW;
  digitalWrite(Config::PIN_BUZZER, level);
}

void setTrafficLight(bool green, bool yellow, bool red) {
  digitalWrite(Config::PIN_LED_GREEN, green ? HIGH : LOW);
  digitalWrite(Config::PIN_LED_YELLOW, yellow ? HIGH : LOW);
  digitalWrite(Config::PIN_LED_RED, red ? HIGH : LOW);
}

}  // namespace

void indicatorsInit() {
  pinMode(Config::PIN_LED_GREEN, OUTPUT);
  pinMode(Config::PIN_LED_YELLOW, OUTPUT);
  pinMode(Config::PIN_LED_RED, OUTPUT);
  pinMode(Config::PIN_BUZZER, OUTPUT);

  setTrafficLight(true, false, false);
  writeBuzzer(false);
}

void indicatorsUpdate(SafetyLevel level, bool emergencyBrake) {
  const uint32_t nowMs = millis();

  switch (level) {
    case SafetyLevel::ALERT: {
      setTrafficLight(false, false, true);
      if (emergencyBrake) {
        writeBuzzer(true);
      } else {
        // Alerta rapida por inclinacion o pico angular: 150 ms ON / 150 ms OFF
        writeBuzzer((nowMs % 300UL) < 150UL);
      }
      break;
    }

    case SafetyLevel::WARNING: {
      setTrafficLight(false, true, false);
      // Advertencia preventiva: 100 ms ON / 700 ms OFF
      writeBuzzer((nowMs % 800UL) < 100UL);
      break;
    }

    case SafetyLevel::NORMAL:
    default:
      setTrafficLight(true, false, false);
      writeBuzzer(false);
      break;
  }
}
