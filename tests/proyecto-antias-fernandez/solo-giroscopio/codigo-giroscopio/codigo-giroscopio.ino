#include <Wire.h>

// Pines I2C del MPU6050
#define PIN_SDA 21
#define PIN_SCL 22
const uint8_t MPU_ADDR = 0x68;

// Semáforo y Buzzer
#define PIN_LED_VERDE    18
#define PIN_LED_AMARILLO 19
#define PIN_LED_ROJO     23
#define PIN_BUZZER       13

// Vector de referencia (posicion plana sobre la mesa)
float refX = 0.0, refY = 0.0, refZ = 1.0;
bool sensorCalibrado = false;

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

void calibrarPosicionInicial() {
  Serial.println("Calibrando MPU6050... manten el carro quieto sobre la mesa (1 seg)...");
  float sumaX = 0, sumaY = 0, sumaZ = 0;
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
    Serial.println("[OK] MPU6050 calibrado a 0.0 grados en su posicion actual.");
  } else {
    sensorCalibrado = false;
    Serial.println("[ERROR] No llegan datos validos del MPU6050. Revisa SDA (D21), SCL (D22), 3V3 y GND.");
  }
}

void setup() {
  Serial.begin(115200);
  Wire.begin(PIN_SDA, PIN_SCL);

  pinMode(PIN_LED_VERDE, OUTPUT);
  pinMode(PIN_LED_AMARILLO, OUTPUT);
  pinMode(PIN_LED_ROJO, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);

  // Despertar el MPU6050
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B);
  Wire.write(0x00);
  Wire.endTransmission(true);

  delay(200);
  calibrarPosicionInicial();
}

void loop() {
  float ux, uy, uz;

  if (!sensorCalibrado || !leerAcelerometroNormalizado(ux, uy, uz)) {
    // Parpadeo amarillo si hay fallo de cableado I2C
    digitalWrite(PIN_LED_VERDE, LOW);
    digitalWrite(PIN_LED_ROJO, LOW);
    digitalWrite(PIN_BUZZER, LOW);
    digitalWrite(PIN_LED_AMARILLO, !digitalRead(PIN_LED_AMARILLO));
    Serial.println("[AVISO] Sin lectura del MPU6050. Verifica SDA=D21 y SCL=D22.");
    delay(300);
    return;
  }

  // Calcular angulo real respecto a la posicion plana inicial (en cualquier direccion)
  float productoPunto = (refX * ux) + (refY * uy) + (refZ * uz);
  productoPunto = constrain(productoPunto, -1.0f, 1.0f);
  float anguloInclinacion = acos(productoPunto) * 180.0f / PI;

  Serial.print("Inclinacion actual: ");
  Serial.print(anguloInclinacion, 1);
  Serial.println(" grados");

  if (anguloInclinacion >= 30.0f) {
    // Riesgo de volcamiento (>= 30 grados)
    digitalWrite(PIN_LED_VERDE, LOW);
    digitalWrite(PIN_LED_AMARILLO, LOW);
    digitalWrite(PIN_LED_ROJO, HIGH);
    digitalWrite(PIN_BUZZER, HIGH);
  } else if (anguloInclinacion >= 15.0f) {
    // Precaucion (15 a 29 grados)
    digitalWrite(PIN_LED_VERDE, LOW);
    digitalWrite(PIN_LED_AMARILLO, HIGH);
    digitalWrite(PIN_LED_ROJO, LOW);
    digitalWrite(PIN_BUZZER, LOW);
  } else {
    // Estable sobre la mesa (< 15 grados)
    digitalWrite(PIN_LED_VERDE, HIGH);
    digitalWrite(PIN_LED_AMARILLO, LOW);
    digitalWrite(PIN_LED_ROJO, LOW);
    digitalWrite(PIN_BUZZER, LOW);
  }

  delay(150);
}