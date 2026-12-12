#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>

// ============================================================================
// CONTRATO BLUETOOTH BLE (Identico al del repositorio)
// ============================================================================
#define BLE_DEVICE_NAME       "Wheelchair-ESP32"
#define BLE_SERVICE_UUID      "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
#define BLE_CONTROL_CHAR_UUID "beb5483e-36e1-4688-b7f5-ea07361b26a8"

// ============================================================================
// PINES DEL ESP32 (30 PINES)
// ============================================================================
const uint8_t PIN_ULTRASONIC_TRIG = 32;
const uint8_t PIN_ULTRASONIC_ECHO = 34; // Solo entrada (con divisor de voltaje)

const uint8_t PIN_MOTOR_ENA = 25;
const uint8_t PIN_MOTOR_IN1 = 26;
const uint8_t PIN_MOTOR_IN2 = 27;
const uint8_t PIN_MOTOR_IN3 = 16; // RX2
const uint8_t PIN_MOTOR_IN4 = 17; // TX2
const uint8_t PIN_MOTOR_ENB = 33;

const uint8_t PIN_LED_GREEN  = 18;
const uint8_t PIN_LED_YELLOW = 19;
const uint8_t PIN_LED_RED    = 23;
const uint8_t PIN_BUZZER     = 13;

// ============================================================================
// VELOCIDADES PWM Y DISTANCIAS DE SEGURIDAD
// ============================================================================
const uint32_t PWM_FREQ_HZ        = 1000;
const uint8_t  PWM_RES_BITS       = 8;
const uint8_t  PWM_CHANNEL_LEFT   = 0;
const uint8_t  PWM_CHANNEL_RIGHT  = 1;

const uint8_t SPEED_FORWARD = 200; // Rango 0 - 255
const uint8_t SPEED_REVERSE = 175;
const uint8_t SPEED_TURN    = 185;

const float DISTANCIA_FRENO_CM      = 25.0; // Bloquea avanzar ('F')
const float DISTANCIA_PRECAUCION_CM = 45.0; // Enciende luz amarilla

volatile char latestCommand = 'S';
volatile bool bleConnected  = false;
bool obstacleBlocked        = false;

// ============================================================================
// CALLBACKS BLUETOOTH BLE
// ============================================================================
class ServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer* pServer) override {
    (void)pServer;
    bleConnected = true;
    latestCommand = 'S';
    Serial.println("[BLE] Celular/PC conectado.");
  }

  void onDisconnect(BLEServer* pServer) override {
    bleConnected = false;
    latestCommand = 'S';
    Serial.println("[BLE] Desconectado. Esperando nueva conexion...");
    pServer->getAdvertising()->start();
  }
};

class ControlCharCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* pCharacteristic) override {
    uint8_t* data = pCharacteristic->getData();
    size_t len = pCharacteristic->getLength();
    if (data != nullptr && len > 0) {
      char cmd = static_cast<char>(data[0]);
      if (cmd == 'F' || cmd == 'B' || cmd == 'L' || cmd == 'R' || cmd == 'S') {
        latestCommand = cmd;
      }
    }
  }
};

// ============================================================================
// CONTROL DE MOTORES (Compatible con ESP32 Core 2.x y 3.x)
// ============================================================================
void writePwm(uint8_t channel, uint8_t pin, uint8_t duty) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  (void)channel;
  ledcWrite(pin, duty);
#else
  ledcWrite(channel, duty);
#endif
}

void setLeftMotor(bool fwd, bool rev, uint8_t speed) {
  digitalWrite(PIN_MOTOR_IN1, fwd ? HIGH : LOW);
  digitalWrite(PIN_MOTOR_IN2, rev ? HIGH : LOW);
  writePwm(PWM_CHANNEL_LEFT, PIN_MOTOR_ENA, speed);
}

void setRightMotor(bool fwd, bool rev, uint8_t speed) {
  digitalWrite(PIN_MOTOR_IN3, fwd ? HIGH : LOW);
  digitalWrite(PIN_MOTOR_IN4, rev ? HIGH : LOW);
  writePwm(PWM_CHANNEL_RIGHT, PIN_MOTOR_ENB, speed);
}

void stopMotors() {
  setLeftMotor(false, false, 0);
  setRightMotor(false, false, 0);
}

void applyMotorCommand(char cmd) {
  switch (cmd) {
    case 'F': // Avanzar
      setLeftMotor(true, false, SPEED_FORWARD);
      setRightMotor(true, false, SPEED_FORWARD);
      break;
    case 'B': // Retroceder
      setLeftMotor(false, true, SPEED_REVERSE);
      setRightMotor(false, true, SPEED_REVERSE);
      break;
    case 'L': // Girar izquierda
      setLeftMotor(false, true, SPEED_TURN);
      setRightMotor(true, false, SPEED_TURN);
      break;
    case 'R': // Girar derecha
      setLeftMotor(true, false, SPEED_TURN);
      setRightMotor(false, true, SPEED_TURN);
      break;
    case 'S':
    default:
      stopMotors();
      break;
  }
}

// ============================================================================
// SENSOR ULTRASONICO Y SEMAFORO
// ============================================================================
float medirDistanciaCm() {
  digitalWrite(PIN_ULTRASONIC_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_ULTRASONIC_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_ULTRASONIC_TRIG, LOW);

  long duracion = pulseIn(PIN_ULTRASONIC_ECHO, HIGH, 25000UL);
  if (duracion == 0) {
    return 400.0; // Sin obstaculo cercano
  }
  return (duracion * 0.0343f) * 0.5f;
}

void actualizarSemaforo(float distanciaCm, bool bloqueoActivo) {
  if (bloqueoActivo) {
    digitalWrite(PIN_LED_GREEN, LOW);
    digitalWrite(PIN_LED_YELLOW, LOW);
    digitalWrite(PIN_LED_RED, HIGH);
    digitalWrite(PIN_BUZZER, HIGH);
  } else if (distanciaCm <= DISTANCIA_PRECAUCION_CM) {
    digitalWrite(PIN_LED_GREEN, LOW);
    digitalWrite(PIN_LED_YELLOW, HIGH);
    digitalWrite(PIN_LED_RED, LOW);
    digitalWrite(PIN_BUZZER, LOW);
  } else {
    digitalWrite(PIN_LED_GREEN, HIGH);
    digitalWrite(PIN_LED_YELLOW, LOW);
    digitalWrite(PIN_LED_RED, LOW);
    digitalWrite(PIN_BUZZER, LOW);
  }
}

// ============================================================================
// CONFIGURACION INICIAL Y BUCLE PRINCIPAL
// ============================================================================
void setup() {
  Serial.begin(115200);

  pinMode(PIN_ULTRASONIC_TRIG, OUTPUT);
  pinMode(PIN_ULTRASONIC_ECHO, INPUT);
  digitalWrite(PIN_ULTRASONIC_TRIG, LOW);

  pinMode(PIN_LED_GREEN, OUTPUT);
  pinMode(PIN_LED_YELLOW, OUTPUT);
  pinMode(PIN_LED_RED, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);

  pinMode(PIN_MOTOR_IN1, OUTPUT);
  pinMode(PIN_MOTOR_IN2, OUTPUT);
  pinMode(PIN_MOTOR_IN3, OUTPUT);
  pinMode(PIN_MOTOR_IN4, OUTPUT);

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(PIN_MOTOR_ENA, PWM_FREQ_HZ, PWM_RES_BITS);
  ledcAttach(PIN_MOTOR_ENB, PWM_FREQ_HZ, PWM_RES_BITS);
#else
  ledcSetup(PWM_CHANNEL_LEFT, PWM_FREQ_HZ, PWM_RES_BITS);
  ledcAttachPin(PIN_MOTOR_ENA, PWM_CHANNEL_LEFT);
  ledcSetup(PWM_CHANNEL_RIGHT, PWM_FREQ_HZ, PWM_RES_BITS);
  ledcAttachPin(PIN_MOTOR_ENB, PWM_CHANNEL_RIGHT);
#endif

  stopMotors();

  // Iniciar servidor Bluetooth BLE
  BLEDevice::init(BLE_DEVICE_NAME);
  BLEServer* pServer = BLEDevice::createServer();
  pServer->setCallbacks(new ServerCallbacks());

  BLEService* pService = pServer->createService(BLE_SERVICE_UUID);
  BLECharacteristic* pCharacteristic = pService->createCharacteristic(
    BLE_CONTROL_CHAR_UUID,
    BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR
  );
  pCharacteristic->setCallbacks(new ControlCharCallbacks());
  pService->start();

  BLEAdvertising* pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(BLE_SERVICE_UUID);
  pAdvertising->setScanResponse(true);
  BLEDevice::startAdvertising();

  Serial.println("[LISTO] Bluetooth BLE activo como: Wheelchair-ESP32");
}

void loop() {
  float distancia = medirDistanciaCm();

  // Histeresis para evitar parpadeos en el borde de 25 cm
  if (!obstacleBlocked && distancia <= DISTANCIA_FRENO_CM) {
    obstacleBlocked = true;
  } else if (obstacleBlocked && distancia >= (DISTANCIA_FRENO_CM + 5.0)) {
    obstacleBlocked = false;
  }

  actualizarSemaforo(distancia, obstacleBlocked);

  char cmd = latestCommand;

  if (!bleConnected) {
    stopMotors();
  } else if (obstacleBlocked && cmd == 'F') {
    // Bloquea avanzar hacia el obstaculo, pero permite 'B', 'L' y 'R'
    stopMotors();
  } else {
    applyMotorCommand(cmd);
  }

  delay(40);
}