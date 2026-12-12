/**
 * ============================================================================
 * PROTOTIPO SILLA DE RUEDAS ELECTRICA - FIRMWARE ESP32 (30 PINES, CH9102X)
 * ============================================================================
 * Arquitectura No Bloqueante (FreeRTOS Dual-Core + millis/micros):
 *   - Core 1 (Prioridad 3, 50 Hz): Control de motores, lectura HC-SR04 / GY-50,
 *     frenado autonomo determinista y semaforo LED / buzzer local.
 *   - Core 0 (Prioridad 1, cada 400 ms o inmediato ante emergencia): Wi-Fi +
 *     HTTP POST /api/telemetry.
 *   - BLE GATT Server (NimBLE): Device Name "Wheelchair-ESP32".
 *
 * PINOUT FINAL ASIGNADO (ESP32 30 PINES):
 *   - GY-50 (L3G4200D) SDA  : GPIO 21 (I2C SDA)
 *   - GY-50 (L3G4200D) SCL  : GPIO 22 (I2C SCL)
 *   - HC-SR04 TRIG          : GPIO 32 (OUTPUT)
 *   - HC-SR04 ECHO          : GPIO 34 (INPUT exclusivo, con divisor 1k / 2k)
 *   - L298N ENA (PWM Izq)   : GPIO 25 (OUTPUT PWM)
 *   - L298N IN1 / IN2 (Izq) : GPIO 26 / GPIO 27 (OUTPUT)
 *   - L298N IN3 / IN4 (Der) : GPIO 16 / GPIO 17 (OUTPUT)
 *   - L298N ENB (PWM Der)   : GPIO 33 (OUTPUT PWM)
 *   - Semaforo LED (V/A/R)  : GPIO 18 / GPIO 19 / GPIO 23 (OUTPUT)
 *   - Buzzer Activo 5V      : GPIO 13 (OUTPUT)
 *
 * DIVISOR DE TENSION EN HC-SR04 ECHO (5V -> 3.3V):
 *   HC-SR04 ECHO (5V) ──[ 1kΩ ]──┬──> ESP32 GPIO 34 (≈ 3.33V, INPUT)
 *                                │
 *                              [ 2kΩ ]
 *                                │
 *                               GND
 * ============================================================================
 */

#include "ble_control.h"
#include "config.h"
#include "gyro_gy50.h"
#include "indicators.h"
#include "motors.h"
#include "telemetry_http.h"
#include "types.h"
#include "ultrasonic.h"

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace {

void controlSafetyTask(void* param) {
  (void)param;
  TickType_t lastWakeTime = xTaskGetTickCount();
  bool obstacleBrakeActive = false;
  bool prevEmergencyBrake = false;

  for (;;) {
    ultrasonicUpdate();
    const float distanceCm = ultrasonicGetDistanceCm();
    const GyroSample gyro = gyroUpdate();

    // Histeresis determinista para frenado autonomo ante obstaculos
    if (!obstacleBrakeActive) {
      if (distanceCm > 0.0f && distanceCm <= Config::OBSTACLE_EMERGENCY_CM) {
        obstacleBrakeActive = true;
      }
    } else {
      if (distanceCm >= Config::OBSTACLE_CLEAR_CM) {
        obstacleBrakeActive = false;
      }
    }

    const bool emergencyBrake = obstacleBrakeActive;

    SafetyLevel safetyLevel = SafetyLevel::NORMAL;
    if (emergencyBrake ||
        (gyro.valid && (gyro.estimatedTiltDeg >= Config::LOCAL_ALERT_TILT_DEG ||
                        gyro.peakAngularRateDps >= Config::LOCAL_GYRO_SPIKE_DPS))) {
      safetyLevel = SafetyLevel::ALERT;
    } else if (distanceCm <= Config::OBSTACLE_WARNING_CM ||
               (gyro.valid && gyro.estimatedTiltDeg >= Config::LOCAL_WARNING_TILT_DEG)) {
      safetyLevel = SafetyLevel::WARNING;
    }

    // Prioridad absoluta de seguridad local sobre cualquier comando BLE
    if (emergencyBrake) {
      motorsEmergencyStop();
    } else if (!bleControlIsConnected()) {
      motorsEmergencyStop();
    } else {
      motorsApplyCommand(bleControlGetCommand());
    }

    indicatorsUpdate(safetyLevel, emergencyBrake);

    const bool urgentEmergency = (emergencyBrake && !prevEmergencyBrake);
    prevEmergencyBrake = emergencyBrake;

    TelemetrySnapshot snapshot{};
    snapshot.distanceCm = distanceCm;
    snapshot.gyroX = gyro.gyroX;
    snapshot.gyroY = gyro.gyroY;
    snapshot.gyroZ = gyro.gyroZ;
    snapshot.estimatedTiltDeg = gyro.estimatedTiltDeg;
    snapshot.emergencyBrake = emergencyBrake;
    snapshot.timestamp = 0;

    telemetryPublishSnapshot(snapshot, urgentEmergency);

    vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(Config::CONTROL_LOOP_PERIOD_MS));
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  Serial.println("[BOOT] Inicializando Silla de Ruedas ESP32...");

  motorsInit();
  indicatorsInit();
  ultrasonicInit();
  gyroInit();
  bleControlInit();
  telemetryHttpInit();

  xTaskCreatePinnedToCore(
      controlSafetyTask,
      "TaskControlSafety",
      4096,
      nullptr,
      3,
      nullptr,
      1);

  Serial.println("[BOOT] Sistema operativo: Control en Core 1, Telemetria en Core 0.");
}

void loop() {
  vTaskDelete(nullptr);
}
