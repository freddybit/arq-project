#pragma once

#include <cstdint>

enum class SafetyLevel : uint8_t {
  NORMAL = 0,
  WARNING = 1,
  ALERT = 2
};

struct GyroSample {
  float gyroX;
  float gyroY;
  float gyroZ;
  float estimatedTiltDeg;
  float peakAngularRateDps;
  bool valid;
};

struct TelemetrySnapshot {
  float distanceCm;
  float gyroX;
  float gyroY;
  float gyroZ;
  float estimatedTiltDeg;
  bool emergencyBrake;
  uint64_t timestamp;
};
