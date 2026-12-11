#include "gyro_gy50.h"
#include "config.h"
#include <Arduino.h>
#include <Wire.h>
#include <cmath>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace {

constexpr uint8_t REG_WHO_AM_I = 0x0F;
constexpr uint8_t REG_CTRL_REG1 = 0x20;
constexpr uint8_t REG_CTRL_REG2 = 0x21;
constexpr uint8_t REG_CTRL_REG3 = 0x22;
constexpr uint8_t REG_CTRL_REG4 = 0x23;
constexpr uint8_t REG_CTRL_REG5 = 0x24;
constexpr uint8_t REG_OUT_X_L = 0x28;

constexpr float DPS_PER_LSB_500 = 0.0175f;  // Sensibilidad +/-500 dps (L3G4200D)
constexpr float GYRO_DEADBAND_DPS = 0.8f;

uint8_t s_i2cAddr = 0x69;
bool s_sensorReady = false;
float s_biasX = 0.0f;
float s_biasY = 0.0f;
float s_biasZ = 0.0f;
float s_angleXDeg = 0.0f;
float s_angleYDeg = 0.0f;
uint32_t s_lastReadUs = 0;

bool readRegister(uint8_t addr, uint8_t reg, uint8_t& value) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }
  if (Wire.requestFrom(static_cast<uint16_t>(addr), static_cast<uint8_t>(1), true) != 1) {
    return false;
  }
  value = static_cast<uint8_t>(Wire.read());
  return true;
}

bool writeRegister(uint8_t addr, uint8_t reg, uint8_t value) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission(true) == 0;
}

bool readRawAxes(int16_t& rx, int16_t& ry, int16_t& rz) {
  Wire.beginTransmission(s_i2cAddr);
  Wire.write(static_cast<uint8_t>(REG_OUT_X_L | 0x80));  // Auto-increment
  if (Wire.endTransmission(false) != 0) {
    return false;
  }
  if (Wire.requestFrom(static_cast<uint16_t>(s_i2cAddr), static_cast<uint8_t>(6), true) != 6) {
    return false;
  }

  const uint8_t xlo = static_cast<uint8_t>(Wire.read());
  const uint8_t xhi = static_cast<uint8_t>(Wire.read());
  const uint8_t ylo = static_cast<uint8_t>(Wire.read());
  const uint8_t yhi = static_cast<uint8_t>(Wire.read());
  const uint8_t zlo = static_cast<uint8_t>(Wire.read());
  const uint8_t zhi = static_cast<uint8_t>(Wire.read());

  rx = static_cast<int16_t>((static_cast<uint16_t>(xhi) << 8) | xlo);
  ry = static_cast<int16_t>((static_cast<uint16_t>(yhi) << 8) | ylo);
  rz = static_cast<int16_t>((static_cast<uint16_t>(zhi) << 8) | zlo);
  return true;
}

bool detectSensor() {
  const uint8_t candidates[2] = {0x69, 0x68};
  for (uint8_t addr : candidates) {
    uint8_t whoAmI = 0;
    if (readRegister(addr, REG_WHO_AM_I, whoAmI)) {
      if (whoAmI == 0xD3 || whoAmI == 0xD4 || whoAmI == 0xD7) {
        s_i2cAddr = addr;
        return true;
      }
    }
  }
  return false;
}

}  // namespace

void gyroInit() {
  Wire.begin(Config::PIN_I2C_SDA, Config::PIN_I2C_SCL);
  Wire.setClock(400000);
  Wire.setTimeOut(50);

  if (!detectSensor()) {
    Serial.println("[GY-50] Sensor no detectado en bus I2C (0x69/0x68).");
    s_sensorReady = false;
    return;
  }

  bool ok = true;
  ok &= writeRegister(s_i2cAddr, REG_CTRL_REG1, 0x0F);  // 100 Hz, normal, X/Y/Z ON
  ok &= writeRegister(s_i2cAddr, REG_CTRL_REG2, 0x00);
  ok &= writeRegister(s_i2cAddr, REG_CTRL_REG3, 0x00);
  ok &= writeRegister(s_i2cAddr, REG_CTRL_REG4, 0x90);  // BDU=1, +/-500 dps
  ok &= writeRegister(s_i2cAddr, REG_CTRL_REG5, 0x00);

  if (!ok) {
    Serial.println("[GY-50] Error configurando registros.");
    s_sensorReady = false;
    return;
  }

  // Calibracion de bias en reposo sin delay() bloqueante
  double sumX = 0.0;
  double sumY = 0.0;
  double sumZ = 0.0;
  uint16_t validCount = 0;

  for (uint8_t i = 0; i < 40; ++i) {
    int16_t rx = 0, ry = 0, rz = 0;
    if (readRawAxes(rx, ry, rz)) {
      sumX += static_cast<double>(rx) * DPS_PER_LSB_500;
      sumY += static_cast<double>(ry) * DPS_PER_LSB_500;
      sumZ += static_cast<double>(rz) * DPS_PER_LSB_500;
      ++validCount;
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }

  if (validCount > 0) {
    s_biasX = static_cast<float>(sumX / validCount);
    s_biasY = static_cast<float>(sumY / validCount);
    s_biasZ = static_cast<float>(sumZ / validCount);
  }

  s_angleXDeg = 0.0f;
  s_angleYDeg = 0.0f;
  s_lastReadUs = micros();
  s_sensorReady = true;
  Serial.printf("[GY-50] Inicializado en 0x%02X (muestras cal: %u)\n", s_i2cAddr, validCount);
}

void gyroResetTilt() {
  s_angleXDeg = 0.0f;
  s_angleYDeg = 0.0f;
}

GyroSample gyroUpdate() {
  GyroSample sample{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false};
  if (!s_sensorReady) {
    return sample;
  }

  int16_t rx = 0, ry = 0, rz = 0;
  if (!readRawAxes(rx, ry, rz)) {
    return sample;
  }

  const uint32_t nowUs = micros();
  float dt = static_cast<float>(nowUs - s_lastReadUs) * 1e-6f;
  s_lastReadUs = nowUs;
  if (dt <= 0.0f || dt > 0.1f) {
    dt = static_cast<float>(Config::CONTROL_LOOP_PERIOD_MS) * 1e-3f;
  }

  float gx = (static_cast<float>(rx) * DPS_PER_LSB_500) - s_biasX;
  float gy = (static_cast<float>(ry) * DPS_PER_LSB_500) - s_biasY;
  float gz = (static_cast<float>(rz) * DPS_PER_LSB_500) - s_biasZ;

  if (fabsf(gx) < GYRO_DEADBAND_DPS) gx = 0.0f;
  if (fabsf(gy) < GYRO_DEADBAND_DPS) gy = 0.0f;
  if (fabsf(gz) < GYRO_DEADBAND_DPS) gz = 0.0f;

  s_angleXDeg += gx * dt;
  s_angleYDeg += gy * dt;

  // Atenuacion lenta de deriva para estabilidad en reposo prolongado
  if (gx == 0.0f) s_angleXDeg *= 0.998f;
  if (gy == 0.0f) s_angleYDeg *= 0.998f;

  const float tiltMag = sqrtf((s_angleXDeg * s_angleXDeg) + (s_angleYDeg * s_angleYDeg));
  const float peakRate = fmaxf(fabsf(gx), fmaxf(fabsf(gy), fabsf(gz)));

  sample.gyroX = gx;
  sample.gyroY = gy;
  sample.gyroZ = gz;
  sample.estimatedTiltDeg = constrain(tiltMag, 0.0f, 90.0f);
  sample.peakAngularRateDps = peakRate;
  sample.valid = true;
  return sample;
}
