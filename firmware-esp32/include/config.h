#pragma once

#include <Arduino.h>
#include <cstdint>

/**
 * ============================================================================
 * PINOUT DEFINITIVO - ESP32 (30 PINES, USB-UART CH9102X)
 * ============================================================================
 * Libre de pines Flash SPI (GPIO 6-11), pines de strapping problemáticos
 * (GPIO 0, 2, 5, 12, 15) y UART0 (GPIO 1, 3).
 *
 * | Subsistema       | Señal          | GPIO | Dirección | Notas                             |
 * |------------------|----------------|------|-----------|-----------------------------------|
 * | GY-50 (L3G4200D) | SDA            |  21  | I2C I/O   | Bus I2C por defecto (3.3V)        |
 * | GY-50 (L3G4200D) | SCL            |  22  | I2C Out   | Bus I2C por defecto (3.3V)        |
 * | HC-SR04          | TRIG           |  32  | Output    | Pulso trigger 10 us               |
 * | HC-SR04          | ECHO           |  34  | Input     | Solo entrada (divisor 1k / 2k)    |
 * | L298N            | ENA (PWM Izq)  |  25  | Output    | Velocidad motor izquierdo (LEDC)  |
 * | L298N            | IN1 (Izq A)    |  26  | Output    | Dirección A motor izquierdo       |
 * | L298N            | IN2 (Izq B)    |  27  | Output    | Dirección B motor izquierdo       |
 * | L298N            | IN3 (Der A)    |  16  | Output    | Dirección A motor derecho         |
 * | L298N            | IN4 (Der B)    |  17  | Output    | Dirección B motor derecho         |
 * | L298N            | ENB (PWM Der)  |  33  | Output    | Velocidad motor derecho (LEDC)    |
 * | Semáforo LED     | Verde          |  18  | Output    | Estado normal / seguro            |
 * | Semáforo LED     | Amarillo       |  19  | Output    | Estado preventivo / warning       |
 * | Semáforo LED     | Rojo           |  23  | Output    | Estado crítico / emergencyBrake   |
 * | Buzzer Activo 5V | SIGNAL         |  13  | Output    | Señalización sonora local         |
 *
 * DIVISOR DE TENSIÓN OBLIGATORIO EN HC-SR04 ECHO (5V -> 3.3V):
 *
 *   HC-SR04 ECHO (5V) ──[ 1kΩ ]──┬──> ESP32 GPIO 34 (≈ 3.33V, INPUT)
 *                                │
 *                              [ 2kΩ ]
 *                                │
 *                               GND
 * ============================================================================
 */

namespace Config {

// Contrato BLE (contracts.md)
constexpr const char* BLE_DEVICE_NAME = "Wheelchair-ESP32";
constexpr const char* BLE_SERVICE_UUID = "4fafc201-1fb5-459e-8fcc-c5c9c331914b";
constexpr const char* BLE_CONTROL_CHAR_UUID = "beb5483e-36e1-4688-b7f5-ea07361b26a8";

// Configuración Wi-Fi y Backend REST (contracts.md)
constexpr const char* WIFI_SSID = "YOUR_WIFI_SSID";
constexpr const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
constexpr const char* BACKEND_TELEMETRY_URL = "http://192.168.1.100:3000/api/telemetry";

// Pines I2C - GY-50 (L3G4200D)
constexpr uint8_t PIN_I2C_SDA = 21;
constexpr uint8_t PIN_I2C_SCL = 22;

// Pines Ultrasónico HC-SR04 (GPIO 34 es estrictamente INPUT)
constexpr uint8_t PIN_ULTRASONIC_TRIG = 32;
constexpr uint8_t PIN_ULTRASONIC_ECHO = 34;

// Pines Puente H L298N
constexpr uint8_t PIN_MOTOR_ENA = 25;
constexpr uint8_t PIN_MOTOR_IN1 = 26;
constexpr uint8_t PIN_MOTOR_IN2 = 27;
constexpr uint8_t PIN_MOTOR_IN3 = 16;
constexpr uint8_t PIN_MOTOR_IN4 = 17;
constexpr uint8_t PIN_MOTOR_ENB = 33;

// Pines Semáforo LED y Buzzer Activo 5V
constexpr uint8_t PIN_LED_GREEN = 18;
constexpr uint8_t PIN_LED_YELLOW = 19;
constexpr uint8_t PIN_LED_RED = 23;
constexpr uint8_t PIN_BUZZER = 13;
constexpr bool BUZZER_ACTIVE_HIGH = true;

// Parámetros PWM L298N
constexpr uint32_t PWM_FREQ_HZ = 1000;
constexpr uint8_t PWM_RES_BITS = 8;
constexpr uint8_t PWM_CHANNEL_LEFT = 0;
constexpr uint8_t PWM_CHANNEL_RIGHT = 1;
constexpr uint8_t MOTOR_SPEED_FORWARD = 200;
constexpr uint8_t MOTOR_SPEED_REVERSE = 170;
constexpr uint8_t MOTOR_SPEED_TURN = 180;

// Umbrales deterministas locales
constexpr float OBSTACLE_EMERGENCY_CM = 25.0f;
constexpr float OBSTACLE_CLEAR_CM = 30.0f;
constexpr float OBSTACLE_WARNING_CM = 45.0f;
constexpr float LOCAL_WARNING_TILT_DEG = 15.0f;
constexpr float LOCAL_ALERT_TILT_DEG = 30.0f;
constexpr float LOCAL_GYRO_SPIKE_DPS = 120.0f;

// Tiempos no bloqueantes
constexpr uint32_t CONTROL_LOOP_PERIOD_MS = 20;
constexpr uint32_t ULTRASONIC_TRIGGER_INTERVAL_MS = 50;
constexpr uint32_t ULTRASONIC_TIMEOUT_US = 25000UL;
constexpr uint32_t TELEMETRY_INTERVAL_MS = 400;
constexpr uint32_t WIFI_RECONNECT_INTERVAL_MS = 5000;
constexpr uint16_t HTTP_CONNECT_TIMEOUT_MS = 1500;
constexpr uint16_t HTTP_RESPONSE_TIMEOUT_MS = 1500;

}  // namespace Config
