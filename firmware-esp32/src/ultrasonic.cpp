#include "ultrasonic.h"
#include "config.h"
#include <Arduino.h>

namespace {

portMUX_TYPE s_echoMux = portMUX_INITIALIZER_UNLOCKED;

volatile uint32_t s_pulseStartUs = 0;
volatile uint32_t s_pulseDurationUs = 0;
volatile bool s_echoHigh = false;
volatile bool s_newSampleReady = false;

bool s_waitingEcho = false;
uint32_t s_lastTriggerMs = 0;
uint32_t s_triggerStartUs = 0;

float s_filterRing[3] = {400.0f, 400.0f, 400.0f};
uint8_t s_ringIdx = 0;
float s_filteredDistanceCm = 400.0f;

float median3(float a, float b, float c) {
  if (a > b) {
    float tmp = a;
    a = b;
    b = tmp;
  }
  if (b > c) {
    float tmp = b;
    b = c;
    c = tmp;
  }
  if (a > b) {
    b = a;
  }
  return b;
}

void pushFilteredSample(float cm) {
  s_filterRing[s_ringIdx] = cm;
  s_ringIdx = static_cast<uint8_t>((s_ringIdx + 1) % 3);
  s_filteredDistanceCm = median3(s_filterRing[0], s_filterRing[1], s_filterRing[2]);
}

void IRAM_ATTR ultrasonicEchoISR() {
  const uint32_t nowUs = micros();
  const int level = digitalRead(Config::PIN_ULTRASONIC_ECHO);

  portENTER_CRITICAL_ISR(&s_echoMux);
  if (level == HIGH) {
    s_pulseStartUs = nowUs;
    s_echoHigh = true;
  } else if (s_echoHigh) {
    s_pulseDurationUs = nowUs - s_pulseStartUs;
    s_echoHigh = false;
    s_newSampleReady = true;
  }
  portEXIT_CRITICAL_ISR(&s_echoMux);
}

void sendTriggerPulse() {
  digitalWrite(Config::PIN_ULTRASONIC_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(Config::PIN_ULTRASONIC_TRIG, HIGH);
  delayMicroseconds(10);  // Pulso hardware de 10 us requerido por HC-SR04
  digitalWrite(Config::PIN_ULTRASONIC_TRIG, LOW);
}

}  // namespace

void ultrasonicInit() {
  pinMode(Config::PIN_ULTRASONIC_TRIG, OUTPUT);
  digitalWrite(Config::PIN_ULTRASONIC_TRIG, LOW);

  // GPIO 34 es estrictamente INPUT (divisor 1k / 2k provee referencia a GND)
  pinMode(Config::PIN_ULTRASONIC_ECHO, INPUT);
  attachInterrupt(digitalPinToInterrupt(Config::PIN_ULTRASONIC_ECHO), ultrasonicEchoISR, CHANGE);

  s_lastTriggerMs = millis();
}

void ultrasonicUpdate() {
  bool hasSample = false;
  uint32_t durationUs = 0;

  portENTER_CRITICAL(&s_echoMux);
  if (s_newSampleReady) {
    hasSample = true;
    durationUs = s_pulseDurationUs;
    s_newSampleReady = false;
  }
  portEXIT_CRITICAL(&s_echoMux);

  if (hasSample) {
    s_waitingEcho = false;
    if (durationUs >= 100UL && durationUs <= Config::ULTRASONIC_TIMEOUT_US) {
      const float distanceCm = (static_cast<float>(durationUs) * 0.0343f) * 0.5f;
      pushFilteredSample(distanceCm);
    } else if (durationUs > Config::ULTRASONIC_TIMEOUT_US) {
      pushFilteredSample(400.0f);
    }
  } else if (s_waitingEcho && (micros() - s_triggerStartUs) > Config::ULTRASONIC_TIMEOUT_US) {
    portENTER_CRITICAL(&s_echoMux);
    s_echoHigh = false;
    s_newSampleReady = false;
    portEXIT_CRITICAL(&s_echoMux);
    s_waitingEcho = false;
    pushFilteredSample(400.0f);
  }

  const uint32_t nowMs = millis();
  if (!s_waitingEcho && (nowMs - s_lastTriggerMs) >= Config::ULTRASONIC_TRIGGER_INTERVAL_MS) {
    s_lastTriggerMs = nowMs;
    s_triggerStartUs = micros();
    s_waitingEcho = true;
    sendTriggerPulse();
  }
}

float ultrasonicGetDistanceCm() {
  return s_filteredDistanceCm;
}
