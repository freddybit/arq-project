#include "telemetry_http.h"
#include "config.h"
#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

namespace {

SemaphoreHandle_t s_snapshotMutex = nullptr;
TaskHandle_t s_telemetryTaskHandle = nullptr;
TelemetrySnapshot s_latestSnapshot{};
bool s_hasSnapshot = false;

float sanitizeFloat(float v) {
  return std::isfinite(v) ? v : 0.0f;
}

void telemetryTask(void* param) {
  (void)param;
  uint32_t lastReconnectMs = millis();
  bool ntpConfigured = false;
  char payload[256];

  for (;;) {
    // Espera 400 ms o despierta inmediatamente ante emergencia
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(Config::TELEMETRY_INTERVAL_MS));

    if (WiFi.status() != WL_CONNECTED) {
      const uint32_t nowMs = millis();
      if ((nowMs - lastReconnectMs) >= Config::WIFI_RECONNECT_INTERVAL_MS) {
        lastReconnectMs = nowMs;
        WiFi.reconnect();
      }
      continue;
    }

    if (!ntpConfigured) {
      configTime(0, 0, "pool.ntp.org", "time.nist.gov");
      ntpConfigured = true;
    }

    TelemetrySnapshot localCopy{};
    bool ready = false;
    if (xSemaphoreTake(s_snapshotMutex, pdMS_TO_TICKS(5)) == pdTRUE) {
      if (s_hasSnapshot) {
        localCopy = s_latestSnapshot;
        ready = true;
      }
      xSemaphoreGive(s_snapshotMutex);
    }

    if (!ready) {
      continue;
    }

    const time_t nowEpoch = time(nullptr);
    const uint64_t ts = (nowEpoch > 1700000000)
                            ? static_cast<uint64_t>(nowEpoch)
                            : static_cast<uint64_t>(millis() / 1000UL);

    const int written = std::snprintf(
        payload,
        sizeof(payload),
        "{\"distanceCm\":%.2f,\"gyroX\":%.2f,\"gyroY\":%.2f,\"gyroZ\":%.2f,"
        "\"estimatedTiltDeg\":%.2f,\"emergencyBrake\":%s,\"timestamp\":%llu}",
        sanitizeFloat(localCopy.distanceCm),
        sanitizeFloat(localCopy.gyroX),
        sanitizeFloat(localCopy.gyroY),
        sanitizeFloat(localCopy.gyroZ),
        sanitizeFloat(localCopy.estimatedTiltDeg),
        localCopy.emergencyBrake ? "true" : "false",
        static_cast<unsigned long long>(ts));

    if (written <= 0 || written >= static_cast<int>(sizeof(payload))) {
      continue;
    }

    WiFiClient client;
    HTTPClient http;
    http.setConnectTimeout(Config::HTTP_CONNECT_TIMEOUT_MS);
    http.setTimeout(Config::HTTP_RESPONSE_TIMEOUT_MS);

    if (http.begin(client, Config::BACKEND_TELEMETRY_URL)) {
      http.addHeader("Content-Type", "application/json");
      http.POST(reinterpret_cast<uint8_t*>(payload), static_cast<size_t>(written));
      http.end();
    }
  }
}

}  // namespace

void telemetryHttpInit() {
  s_snapshotMutex = xSemaphoreCreateMutex();

  WiFi.mode(WIFI_STA);
  // WIFI_PS_MIN_MODEM es obligatorio para coexistencia estable BLE + Wi-Fi en ESP32
  WiFi.setSleep(WIFI_PS_MIN_MODEM);
  WiFi.setAutoReconnect(true);
  WiFi.begin(Config::WIFI_SSID, Config::WIFI_PASSWORD);

  xTaskCreatePinnedToCore(
      telemetryTask,
      "TaskTelemetryHttp",
      8192,
      nullptr,
      1,
      &s_telemetryTaskHandle,
      0);

  Serial.println("[WiFi/HTTP] Tarea de telemetria iniciada en Core 0.");
}

void telemetryPublishSnapshot(const TelemetrySnapshot& snap, bool urgentEmergency) {
  if (s_snapshotMutex == nullptr) {
    return;
  }

  if (xSemaphoreTake(s_snapshotMutex, pdMS_TO_TICKS(5)) == pdTRUE) {
    s_latestSnapshot = snap;
    s_hasSnapshot = true;
    xSemaphoreGive(s_snapshotMutex);
  }

  if (urgentEmergency && s_telemetryTaskHandle != nullptr) {
    xTaskNotifyGive(s_telemetryTaskHandle);
  }
}
