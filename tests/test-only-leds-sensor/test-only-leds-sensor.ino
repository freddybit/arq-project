// Pines del Sensor Ultrasónico HC-SR04
const int TRIG_PIN = 5;
const int ECHO_PIN = 18;

// Pines del Módulo Semáforo LED
const int LED_VERDE = 19;
const int LED_AMARILLO = 23;
const int LED_ROJO = 4;

// Pin del Buzzer Activo
const int BUZZER_PIN = 13;

void setup() {
  Serial.begin(115200);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  pinMode(LED_VERDE, OUTPUT);
  pinMode(LED_AMARILLO, OUTPUT);
  pinMode(LED_ROJO, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  // Asegurar que todo inicie apagado
  digitalWrite(TRIG_PIN, LOW);
  digitalWrite(LED_VERDE, LOW);
  digitalWrite(LED_AMARILLO, LOW);
  digitalWrite(LED_ROJO, LOW);
  digitalWrite(BUZZER_PIN, LOW);
}

long medirDistanciaCm() {
  // Enviar pulso ultrasónico de 10 microsegundos
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  // Medir tiempo de regreso (límite de 30 ms para evitar bloqueos)
  long duracion = pulseIn(ECHO_PIN, HIGH, 30000);
  if (duracion == 0) {
    return 999; // Sin obstáculo cercano detectado
  }
  return duracion * 0.034 / 2;
}

void loop() {
  long distancia = medirDistanciaCm();

  Serial.print("Distancia: ");
  Serial.print(distancia);
  Serial.println(" cm");

  if (distancia > 40) {
    // Camino libre: luz verde
    digitalWrite(LED_VERDE, HIGH);
    digitalWrite(LED_AMARILLO, LOW);
    digitalWrite(LED_ROJO, LOW);
    digitalWrite(BUZZER_PIN, LOW);
  } 
  else if (distancia >= 20 && distancia <= 40) {
    // Precaución: luz amarilla
    digitalWrite(LED_VERDE, LOW);
    digitalWrite(LED_AMARILLO, HIGH);
    digitalWrite(LED_ROJO, LOW);
    digitalWrite(BUZZER_PIN, LOW);
  } 
  else {
    // Obstáculo cerca (< 20 cm): luz roja y alarma sonora
    digitalWrite(LED_VERDE, LOW);
    digitalWrite(LED_AMARILLO, LOW);
    digitalWrite(LED_ROJO, HIGH);
    digitalWrite(BUZZER_PIN, HIGH);  
  }
  delay(200);
}