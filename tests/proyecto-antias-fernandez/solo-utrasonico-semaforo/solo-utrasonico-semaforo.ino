// --- DEFINICIÓN DE PINES (SEGÚN TU CONEXIÓN) ---
// Sensor Ultrasónico HC-SR04
#define PIN_TRIG 32
#define PIN_ECHO 34  // Pin solo de entrada, ideal para el divisor de voltaje

// Semáforo LED
#define PIN_LED_VERDE    18
#define PIN_LED_AMARILLO 19
#define PIN_LED_ROJO     23

// Buzzer Activo
#define PIN_BUZZER 13

// Pines de motores (se mantienen apagados en esta prueba)
#define IN1 26
#define IN2 27
#define IN3 16
#define IN4 17

void setup() {
  Serial.begin(115200);

  // Configurar sensor, LEDs y buzzer
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_LED_VERDE, OUTPUT);
  pinMode(PIN_LED_AMARILLO, OUTPUT);
  pinMode(PIN_LED_ROJO, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);

  // Asegurar motores totalmente detenidos
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);

  // Estado inicial apagado
  digitalWrite(PIN_TRIG, LOW);
  digitalWrite(PIN_LED_VERDE, LOW);
  digitalWrite(PIN_LED_AMARILLO, LOW);
  digitalWrite(PIN_LED_ROJO, LOW);
  digitalWrite(PIN_BUZZER, LOW);

  Serial.println("Prueba iniciada: Ultrasonico (D32/D34) + Semaforo (D18/D19/D23) + Buzzer (D13)");
}

float medirDistanciaCM() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);

  long duracion = pulseIn(PIN_ECHO, HIGH, 30000);
  if (duracion == 0) {
    return -1;
  }
  return (duracion * 0.0343) / 2.0;
}

void loop() {
  float distancia = medirDistanciaCM();

  if (distancia < 0 || distancia > 30.0) {
    // VÍA LIBRE (> 30 cm): LED Verde
    digitalWrite(PIN_LED_VERDE, HIGH);
    digitalWrite(PIN_LED_AMARILLO, LOW);
    digitalWrite(PIN_LED_ROJO, LOW);
    digitalWrite(PIN_BUZZER, LOW);
    Serial.println("Via libre (> 30 cm) -> LED VERDE (D18)");
  } 
  else if (distancia > 15.0 && distancia <= 30.0) {
    // PRECAUCIÓN (15 cm a 30 cm): LED Amarillo
    digitalWrite(PIN_LED_VERDE, LOW);
    digitalWrite(PIN_LED_AMARILLO, HIGH);
    digitalWrite(PIN_LED_ROJO, LOW);
    digitalWrite(PIN_BUZZER, LOW);
    Serial.print("Precaucion: ");
    Serial.print(distancia);
    Serial.println(" cm -> LED AMARILLO (D19)");
  } 
  else {
    // PELIGRO INMINENTE (<= 15 cm): LED Rojo + Buzzer
    digitalWrite(PIN_LED_VERDE, LOW);
    digitalWrite(PIN_LED_AMARILLO, LOW);
    digitalWrite(PIN_LED_ROJO, HIGH);
    digitalWrite(PIN_BUZZER, HIGH);
    Serial.print("PELIGRO: ");
    Serial.print(distancia);
    Serial.println(" cm -> LED ROJO (D23) + BUZZER (D13)");
  }

  delay(150);
}