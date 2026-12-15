/**
 * ============================================================================
 * SILLA DE RUEDAS ELECTRICA - CODIGO UNIFICADO FINAL (ARDUINO IDE / ESP32)
 * ============================================================================
 * Basado y respetando 100% el codigo probado en hardware real de Manuel Antias:
 *   1) tests/.../motores-sensor-semaforo/motores-sensor-semaforo.ino
 *      -> BLE GATT ("Wheelchair-ESP32"), motores L298N (Core 2.x y 3.x),
 *         ultrasonico HC-SR04 (freno <= 25 cm con histeresis +5 cm, aviso <= 45 cm),
 *         semaforo LED y buzzer activo.
 *   2) tests/.../solo-giroscopio/codigo-giroscopio/codigo-giroscopio.ino
 *      -> Sensor MPU6050 (I2C 0x68, SDA=21, SCL=22), calibracion inicial del
 *         vector plano de referencia y calculo de inclinacion real (acos),
 *         umbrales de 15 deg (precaucion) y 30 deg (volcamiento).
 *   3) Integracion Wi-Fi + HTTP POST /api/telemetry (Core 0, no bloqueante):
 *      -> Envia telemetria cada 400 ms (o inmediato ante emergencia) al
 *         backend NestJS para visualizar en tiempo real en app-monitor-sse.
 *
 * IMPORTANTE PARA COMPILAR EN ARDUINO IDE (BLE + Wi-Fi juntos):
 *   - Placa: "ESP32 Dev Module" (o "DOIT ESP32 DEVKIT V1")
 *   - Tools -> Partition Scheme -> "Huge APP (3MB No OTA/1MB SPIFFS)"
 *     (o "Minimal SPIFFS") para que BLE + Wi-Fi quepan en la memoria Flash.
 *
 * ANTES DE SUBIR AL ESP32:
 *   - Edita WIFI_SSID, WIFI_PASSWORD y BACKEND_TELEMETRY_URL con los datos
 *     de tu red Wi-Fi (2.4 GHz) y la IP local del PC donde corre backend-api.
 *   - Si no deseas usar Wi-Fi en una prueba local, deja WIFI_SSID sin cambiar
 *     o pon ENABLE_WIFI_TELEMETRY en false: BLE, motores y sensores funcionaran
 *     igual de forma 100% autonoma.
 * ============================================================================
 */

#include <Arduino.h>
#include <Wire.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

// ============================================================================
// CONFIGURACION WI-FI Y BACKEND REST (EDITAR ANTES DE SUBIR)
// ============================================================================
const bool  ENABLE_WIFI_TELEMETRY = true;
const char* WIFI_SSID             = "TU_WIFI_SSID";
const char* WIFI_PASSWORD         = "TU_WIFI_PASSWORD";
const char* BACKEND_TELEMETRY_URL = "http://192.168.1.100:3000/api/telemetry";

const uint32_t TELEMETRY_INTERVAL_MS      = 400;
const uint32_t WIFI_RECONNECT_INTERVAL_MS = 5000;
const uint16_t HTTP_CONNECT_TIMEOUT_MS    = 1500;
const uint16_t HTTP_RESPONSE_TIMEOUT_MS   = 1500;

// ============================================================================
// CONTRATO BLUETOOTH BLE (Identico al repositorio y codigo de Manuel)
// ============================================================================
#define BLE_DEVICE_NAME       "Wheelchair-ESP32"
#define BLE_SERVICE_UUID      "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
#define BLE_CONTROL_CHAR_UUID "beb5483e-36e1-4688-b7f5-ea07361b26a8"

// ============================================================================
// PINES DEL ESP32 (30 PINES) - EXACTOS AL CABLEADO REAL DE MANUEL
// ============================================================================
// Sensor Ultrasonico HC-SR04
const uint8_t PIN_ULTRASONIC_TRIG = 32;
const uint8_t PIN_ULTRASONIC_ECHO = 34; // Solo entrada (con divisor de voltaje 1k/2k)

// Sensor IMU MPU6050 (I2C)
const uint8_t PIN_SDA  = 21;
const uint8_t PIN_SCL  = 22;
const uint8_t MPU_ADDR = 0x68;

// Puente H L298N (Motores)
const uint8_t PIN_MOTOR_ENA = 25;
const uint8_t PIN_MOTOR_IN1 = 26;
const uint8_t PIN_MOTOR_IN2 = 27;
const uint8_t PIN_MOTOR_IN3 = 16; // RX2
const uint8_t PIN_MOTOR_IN4 = 17; // TX2
const uint8_t PIN_MOTOR_ENB = 33;

// Semaforo LED y Buzzer Activo 5V
const uint8_t PIN_LED_GREEN  = 18;
const uint8_t PIN_LED_YELLOW = 19;
const uint8_t PIN_LED_RED    = 23;
const uint8_t PIN_BUZZER     = 13;

// ============================================================================
// VELOCIDADES PWM Y UMBRALES DE SEGURIDAD (EXACTOS A MANUEL)
// ============================================================================
const uint32_t PWM_FREQ_HZ       = 1000;
const uint8_t  PWM_RES_BITS      = 8;
const uint8_t  PWM_CHANNEL_LEFT  = 0;
const uint8_t  PWM_CHANNEL_RIGHT = 1;

const uint8_t SPEED_FORWARD = 200; // Rango 0 - 255
const uint8_t SPEED_REVERSE = 175;
const uint8_t SPEED_TURN    = 185;

// Ultrasonico HC-SR04
const float DISTANCIA_FRENO_CM      = 25.0f; // Bloquea avanzar ('F')
const float DISTANCIA_HISTERESIS_CM = 5.0f;  // Libera al superar 30.0 cm
const float DISTANCIA_PRECAUCION_CM = 45.0f; // Enciende luz amarilla

// MPU6050 Inclinacion
const float INCLINACION_PRECAUCION_DEG = 15.0f; // Precaucion (15 a 29.9 deg)
const float INCLINACION_ALERTA_DEG     = 30.0f; // Riesgo de volcamiento (>= 30 deg)

// ============================================================================
// ESTADO GLOBAL
// ============================================================================
volatile char latestCommand = 'S';
volatile bool bleConnected  = false;
bool obstacleBlocked        = false;

// Vector de referencia MPU6050 (posicion plana calibrada al iniciar)
float refX = 0.0f, refY = 0.0f, refZ = 1.0f;
bool sensorCalibrado = false;
uint32_t lastMpuWarnMs = 0;

// Estado compartido hacia tarea de telemetria en Core 0
struct TelemetrySnapshot {
  float distanceCm;
  float gyroX;
  float gyroY;
  float gyroZ;
  float estimatedTiltDeg;
  bool  emergencyBrake;
};

SemaphoreHandle_t s_snapshotMutex      = nullptr;
TaskHandle_t      s_telemetryTaskHandle = nullptr;
TelemetrySnapshot s_latestSnapshot      = {400.0f, 0.0f, 0.0f, 0.0f, 0.0f, false};
bool              s_hasSnapshot         = false;
bool              prevEmergencyTrigger  = false;

// ============================================================================
// CALLBACKS BLUETOOTH BLE (Identicos al codigo de Manuel)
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
// CONTROL DE MOTORES (Compatible con ESP32 Core 2.x y 3.x - Codigo de Manuel)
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
  // Mapeo calibrado al cableado fisico real del puente H L298N en el chasis:
  //   - IN1/IN2 (ENA) mueve la rueda derecha (true, false = adelante)
  //   - IN3/IN4 (ENB) mueve la rueda izquierda invertida (false, true = adelante)
  switch (cmd) {
    case 'F': // Avanzar (ambas ruedas hacia adelante)
      setLeftMotor(true, false, SPEED_FORWARD);
      setRightMotor(false, true, SPEED_FORWARD);
      break;
    case 'B': // Retroceder (ambas ruedas hacia atras)
      setLeftMotor(false, true, SPEED_REVERSE);
      setRightMotor(true, false, SPEED_REVERSE);
      break;
    case 'L': // Girar a la izquierda
      setLeftMotor(true, false, SPEED_TURN);
      setRightMotor(true, false, SPEED_TURN);
      break;
    case 'R': // Girar a la derecha
      setLeftMotor(false, true, SPEED_TURN);
      setRightMotor(false, true, SPEED_TURN);
      break;
    case 'S':
    default:
      stopMotors();
      break;
  }
}

// ============================================================================
// SENSOR ULTRASONICO HC-SR04 (Codigo de Manuel)
// ============================================================================
float medirDistanciaCm() {
  digitalWrite(PIN_ULTRASONIC_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_ULTRASONIC_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_ULTRASONIC_TRIG, LOW);

  long duracion = pulseIn(PIN_ULTRASONIC_ECHO, HIGH, 25000UL);
  if (duracion == 0) {
    return 400.0f; // Sin obstaculo cercano
  }
  return (duracion * 0.0343f) * 0.5f;
}

// ============================================================================
// SENSOR MPU6050: ACELEROMETRO (INCLINACION DE MANUEL) + GIROSCOPIO (3 EJES)
// ============================================================================
bool leerAcelerometroNormalizado(float &ux, float &uy, float &uz) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return false;

  Wire.requestFrom(MPU_ADDR, (uint8_t)6, (uint8_t)true);
  if (Wire.available() != 6) return false;

  int16_t rawX = (Wire.read() << 8) | Wire.read();
  int16_t rawY = (Wire.read() << 8) | Wire.read();
  int16_t rawZ = (Wire.read() << 8) | Wire.read();

  // Descartar lecturas invalidas (bus desconectado)
  if (rawX == -1 && rawY == -1 && rawZ == -1) return false;

  float ax = rawX / 16384.0f;
  float ay = rawY / 16384.0f;
  float az = rawZ / 16384.0f;

  float magnitud = sqrt(ax * ax + ay * ay + az * az);
  if (magnitud < 0.2f) return false;

  ux = ax / magnitud;
  uy = ay / magnitud;
  uz = az / magnitud;
  return true;
}

bool leerGiroscopioDps(float &gx, float &gy, float &gz) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x43); // Registros GYRO_XOUT_H .. GYRO_ZOUT_L (+/-250 deg/s)
  if (Wire.endTransmission(false) != 0) return false;

  Wire.requestFrom(MPU_ADDR, (uint8_t)6, (uint8_t)true);
  if (Wire.available() != 6) return false;

  int16_t rawGx = (Wire.read() << 8) | Wire.read();
  int16_t rawGy = (Wire.read() << 8) | Wire.read();
  int16_t rawGz = (Wire.read() << 8) | Wire.read();

  if (rawGx == -1 && rawGy == -1 && rawGz == -1) return false;

  // Escala por defecto del MPU6050 (+/-250 deg/s): 131.0 LSB por deg/s
  gx = rawGx / 131.0f;
  gy = rawGy / 131.0f;
  gz = rawGz / 131.0f;
  return true;
}

void calibrarPosicionInicial() {
  Serial.println("[MPU6050] Calibrando... manten el carro quieto sobre la mesa (1 seg)...");
  float sumaX = 0.0f, sumaY = 0.0f, sumaZ = 0.0f;
  int validas = 0;

  for (int i = 0; i < 25; i++) {
    float ux, uy, uz;
    if (leerAcelerometroNormalizado(ux, uy, uz)) {
      sumaX += ux;
      sumaY += uy;
      sumaZ += uz;
      validas++;
    }
    delay(20);
  }

  if (validas >= 10) {
    float mag = sqrt(sumaX * sumaX + sumaY * sumaY + sumaZ * sumaZ);
    refX = sumaX / mag;
    refY = sumaY / mag;
    refZ = sumaZ / mag;
    sensorCalibrado = true;
    Serial.println("[MPU6050] Calibrado a 0.0 grados en su posicion actual.");
  } else {
    sensorCalibrado = false;
    Serial.println("[MPU6050] AVISO: Sin datos validos. Revisa SDA (D21), SCL (D22), 3V3 y GND.");
    Serial.println("[MPU6050] El control BLE, motores y ultrasonico seguiran operativos.");
  }
}

// ============================================================================
// SEMAFORO LED + BUZZER UNIFICADO (ULTRASONICO + MPU6050)
// ============================================================================
void actualizarSemaforoUnificado(float distanciaCm, bool bloqueoActivo, float anguloInclinacion, bool mpuOk) {
  const bool peligroObstaculo   = bloqueoActivo;
  const bool peligroInclinacion = mpuOk && (anguloInclinacion >= INCLINACION_ALERTA_DEG);

  const bool avisoObstaculo   = (distanciaCm <= DISTANCIA_PRECAUCION_CM);
  const bool avisoInclinacion = mpuOk && (anguloInclinacion >= INCLINACION_PRECAUCION_DEG);

  if (peligroObstaculo || peligroInclinacion) {
    // ESTADO CRITICO (Obstaculo <= 25 cm o Inclinacion >= 30 deg): LED Rojo + Buzzer
    digitalWrite(PIN_LED_GREEN, LOW);
    digitalWrite(PIN_LED_YELLOW, LOW);
    digitalWrite(PIN_LED_RED, HIGH);
    digitalWrite(PIN_BUZZER, HIGH);
  } else if (avisoObstaculo || avisoInclinacion) {
    // PRECAUCION (Obstaculo <= 45 cm o Inclinacion >= 15 deg): LED Amarillo
    digitalWrite(PIN_LED_GREEN, LOW);
    digitalWrite(PIN_LED_YELLOW, HIGH);
    digitalWrite(PIN_LED_RED, LOW);
    digitalWrite(PIN_BUZZER, LOW);
  } else {
    // OPERACION NORMAL / VIA LIBRE: LED Verde
    digitalWrite(PIN_LED_GREEN, HIGH);
    digitalWrite(PIN_LED_YELLOW, LOW);
    digitalWrite(PIN_LED_RED, LOW);
    digitalWrite(PIN_BUZZER, LOW);
  }
}

// ============================================================================
// TELEMETRIA WI-FI HTTP POST /api/telemetry (CORE 0 - NO BLOQUEANTE)
// ============================================================================
static float sanitizeFloat(float v) {
  return std::isfinite(v) ? v : 0.0f;
}

void telemetryTask(void* param) {
  (void)param;
  uint32_t lastReconnectMs = millis();
  bool ntpConfigured = false;
  char payload[256];

  for (;;) {
    // Espera 400 ms o despierta de inmediato cuando ocurre emergencia
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(TELEMETRY_INTERVAL_MS));

    if (WiFi.status() != WL_CONNECTED) {
      const uint32_t nowMs = millis();
      if ((nowMs - lastReconnectMs) >= WIFI_RECONNECT_INTERVAL_MS) {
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
    if (s_snapshotMutex != nullptr && xSemaphoreTake(s_snapshotMutex, pdMS_TO_TICKS(5)) == pdTRUE) {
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
    http.setConnectTimeout(HTTP_CONNECT_TIMEOUT_MS);
    http.setTimeout(HTTP_RESPONSE_TIMEOUT_MS);

    if (http.begin(client, BACKEND_TELEMETRY_URL)) {
      http.addHeader("Content-Type", "application/json");
      http.POST(reinterpret_cast<uint8_t*>(payload), static_cast<size_t>(written));
      http.end();
    }
  }
}

void iniciarTelemetriaWifi() {
  if (!ENABLE_WIFI_TELEMETRY || strcmp(WIFI_SSID, "TU_WIFI_SSID") == 0) {
    Serial.println("[WiFi] Telemetria desactivada (configura WIFI_SSID para activarla).");
    return;
  }

  s_snapshotMutex = xSemaphoreCreateMutex();

  WiFi.mode(WIFI_STA);
  // WIFI_PS_MIN_MODEM es obligatorio para coexistencia estable BLE + Wi-Fi en ESP32
  WiFi.setSleep(WIFI_PS_MIN_MODEM);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  xTaskCreatePinnedToCore(
      telemetryTask,
      "TaskTelemetryHttp",
      8192,
      nullptr,
      1,
      &s_telemetryTaskHandle,
      0);

  Serial.print("[WiFi] Conectando a ");
  Serial.print(WIFI_SSID);
  Serial.print(" -> ");
  Serial.println(BACKEND_TELEMETRY_URL);
}

void publicarSnapshotTelemetria(const TelemetrySnapshot& snap, bool urgente) {
  if (s_snapshotMutex == nullptr) {
    return;
  }

  if (xSemaphoreTake(s_snapshotMutex, pdMS_TO_TICKS(5)) == pdTRUE) {
    s_latestSnapshot = snap;
    s_hasSnapshot = true;
    xSemaphoreGive(s_snapshotMutex);
  }

  if (urgente && s_telemetryTaskHandle != nullptr) {
    xTaskNotifyGive(s_telemetryTaskHandle);
  }
}

// ============================================================================
// CONFIGURACION INICIAL Y BUCLE PRINCIPAL
// ============================================================================
void setup() {
  Serial.begin(115200);
  Serial.println("\n[BOOT] Inicializando Silla de Ruedas ESP32 (Codigo Unificado)...");

  // 1) Pines HC-SR04
  pinMode(PIN_ULTRASONIC_TRIG, OUTPUT);
  pinMode(PIN_ULTRASONIC_ECHO, INPUT);
  digitalWrite(PIN_ULTRASONIC_TRIG, LOW);

  // 2) Pines Semaforo LED y Buzzer
  pinMode(PIN_LED_GREEN, OUTPUT);
  pinMode(PIN_LED_YELLOW, OUTPUT);
  pinMode(PIN_LED_RED, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_LED_GREEN, LOW);
  digitalWrite(PIN_LED_YELLOW, LOW);
  digitalWrite(PIN_LED_RED, LOW);
  digitalWrite(PIN_BUZZER, LOW);

  // 3) Pines Motores L298N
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

  // 4) Inicializar MPU6050 en I2C (SDA=21, SCL=22) - Codigo de Manuel
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B); // PWR_MGMT_1
  Wire.write(0x00); // Despertar MPU6050
  Wire.endTransmission(true);
  delay(200);
  calibrarPosicionInicial();

  // 5) Iniciar servidor Bluetooth BLE - Codigo de Manuel
  BLEDevice::init(BLE_DEVICE_NAME);
  BLEServer* pServer = BLEDevice::createServer();
  pServer->setCallbacks(new ServerCallbacks());

  BLEService* pService = pServer->createService(BLE_SERVICE_UUID);
  BLECharacteristic* pCharacteristic = pService->createCharacteristic(
      BLE_CONTROL_CHAR_UUID,
      BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  pCharacteristic->setCallbacks(new ControlCharCallbacks());
  pService->start();

  BLEAdvertising* pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(BLE_SERVICE_UUID);
  pAdvertising->setScanResponse(true);
  BLEDevice::startAdvertising();

  Serial.println("[LISTO] Bluetooth BLE activo como: Wheelchair-ESP32");

  // 6) Iniciar telemetria Wi-Fi HTTP en Core 0 (no bloqueante)
  iniciarTelemetriaWifi();
}

void loop() {
  // 1) Lectura de distancia HC-SR04 + histeresis exacta de Manuel (25 cm / 30 cm)
  const float distancia = medirDistanciaCm();

  if (!obstacleBlocked && distancia <= DISTANCIA_FRENO_CM) {
    obstacleBlocked = true;
  } else if (obstacleBlocked && distancia >= (DISTANCIA_FRENO_CM + DISTANCIA_HISTERESIS_CM)) {
    obstacleBlocked = false;
  }

  // 2) Lectura de inclinacion MPU6050 (exacta de Manuel) + giroscopio 3 ejes
  float ux = 0.0f, uy = 0.0f, uz = 1.0f;
  float anguloInclinacion = 0.0f;
  float gx = 0.0f, gy = 0.0f, gz = 0.0f;
  bool mpuOk = false;

  if (sensorCalibrado && leerAcelerometroNormalizado(ux, uy, uz)) {
    float productoPunto = (refX * ux) + (refY * uy) + (refZ * uz);
    productoPunto = constrain(productoPunto, -1.0f, 1.0f);
    anguloInclinacion = acos(productoPunto) * 180.0f / PI;
    mpuOk = true;
    leerGiroscopioDps(gx, gy, gz);
  } else {
    const uint32_t nowMs = millis();
    if (nowMs - lastMpuWarnMs >= 2000UL) {
      lastMpuWarnMs = nowMs;
      Serial.println("[AVISO] Sin lectura valida del MPU6050 (SDA=D21, SCL=D22).");
    }
  }

  // 3) Actualizar semaforo LED y buzzer unificado
  actualizarSemaforoUnificado(distancia, obstacleBlocked, anguloInclinacion, mpuOk);

  // 4) Control de motores (exacto al comportamiento de Manuel)
  const char cmd = latestCommand;

  if (!bleConnected) {
    stopMotors();
  } else if (obstacleBlocked && cmd == 'F') {
    // Bloquea avanzar hacia el obstaculo, pero permite 'B', 'L' y 'R'
    stopMotors();
  } else {
    applyMotorCommand(cmd);
  }

  // 5) Publicar telemetria hacia Core 0 (inmediato si hay emergencia nueva)
  const bool emergenciaActiva = obstacleBlocked || (mpuOk && anguloInclinacion >= INCLINACION_ALERTA_DEG);
  const bool urgente = emergenciaActiva && !prevEmergencyTrigger;
  prevEmergencyTrigger = emergenciaActiva;

  TelemetrySnapshot snap{};
  snap.distanceCm       = distancia;
  snap.gyroX            = gx;
  snap.gyroY            = gy;
  snap.gyroZ            = gz;
  snap.estimatedTiltDeg = anguloInclinacion;
  snap.emergencyBrake   = obstacleBlocked;
  publicarSnapshotTelemetria(snap, urgente);

  delay(40);
}
