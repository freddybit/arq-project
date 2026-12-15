#include "motors.h"
#include "config.h"
#include <Arduino.h>

namespace {

void writePwm(uint8_t channel, uint8_t pin, uint8_t duty) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  (void)channel;
  ledcWrite(pin, duty);
#else
  ledcWrite(channel, duty);
#endif
}

void setLeftMotor(bool forward, bool backward, uint8_t speed) {
  digitalWrite(Config::PIN_MOTOR_IN1, forward ? HIGH : LOW);
  digitalWrite(Config::PIN_MOTOR_IN2, backward ? HIGH : LOW);
  writePwm(Config::PWM_CHANNEL_LEFT, Config::PIN_MOTOR_ENA, speed);
}

void setRightMotor(bool forward, bool backward, uint8_t speed) {
  digitalWrite(Config::PIN_MOTOR_IN3, forward ? HIGH : LOW);
  digitalWrite(Config::PIN_MOTOR_IN4, backward ? HIGH : LOW);
  writePwm(Config::PWM_CHANNEL_RIGHT, Config::PIN_MOTOR_ENB, speed);
}

}  // namespace

void motorsInit() {
  pinMode(Config::PIN_MOTOR_IN1, OUTPUT);
  pinMode(Config::PIN_MOTOR_IN2, OUTPUT);
  pinMode(Config::PIN_MOTOR_IN3, OUTPUT);
  pinMode(Config::PIN_MOTOR_IN4, OUTPUT);

#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(Config::PIN_MOTOR_ENA, Config::PWM_FREQ_HZ, Config::PWM_RES_BITS);
  ledcAttach(Config::PIN_MOTOR_ENB, Config::PWM_FREQ_HZ, Config::PWM_RES_BITS);
#else
  ledcSetup(Config::PWM_CHANNEL_LEFT, Config::PWM_FREQ_HZ, Config::PWM_RES_BITS);
  ledcAttachPin(Config::PIN_MOTOR_ENA, Config::PWM_CHANNEL_LEFT);
  ledcSetup(Config::PWM_CHANNEL_RIGHT, Config::PWM_FREQ_HZ, Config::PWM_RES_BITS);
  ledcAttachPin(Config::PIN_MOTOR_ENB, Config::PWM_CHANNEL_RIGHT);
#endif

  motorsEmergencyStop();
}

void motorsEmergencyStop() {
  setLeftMotor(false, false, 0);
  setRightMotor(false, false, 0);
}

void motorsApplyCommand(char cmd) {
  // Mapeo calibrado al cableado fisico real del puente H L298N en el chasis:
  //   - IN1/IN2 (ENA) mueve la rueda derecha (true, false = adelante)
  //   - IN3/IN4 (ENB) mueve la rueda izquierda invertida (false, true = adelante)
  switch (cmd) {
    case 'F':
      setLeftMotor(true, false, Config::MOTOR_SPEED_FORWARD);
      setRightMotor(false, true, Config::MOTOR_SPEED_FORWARD);
      break;
    case 'B':
      setLeftMotor(false, true, Config::MOTOR_SPEED_REVERSE);
      setRightMotor(true, false, Config::MOTOR_SPEED_REVERSE);
      break;
    case 'L':
      setLeftMotor(true, false, Config::MOTOR_SPEED_TURN);
      setRightMotor(true, false, Config::MOTOR_SPEED_TURN);
      break;
    case 'R':
      setLeftMotor(false, true, Config::MOTOR_SPEED_TURN);
      setRightMotor(false, true, Config::MOTOR_SPEED_TURN);
      break;
    case 'S':
    default:
      motorsEmergencyStop();
      break;
  }
}
