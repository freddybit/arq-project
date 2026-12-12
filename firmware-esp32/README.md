# Firmware ESP32 — Silla de Ruedas Eléctrica (`firmware-esp32/`)

Firmware C++ (PlatformIO / Arduino Framework) no bloqueante para ESP32 de 30 pines (CH9102X) con control BLE de baja latencia, seguridad local determinista y telemetría Wi-Fi HTTP.

## Pinout Final (ESP32 30 Pines)

| Subsistema | Señal | GPIO | Dirección | Notas |
|---|---|---|---|---|
| **GY-50 (L3G4200D)** | `SDA` | `GPIO 21` | I2C I/O | Bus I2C por defecto (3.3V) |
| **GY-50 (L3G4200D)** | `SCL` | `GPIO 22` | I2C Out | Bus I2C por defecto (3.3V) |
| **HC-SR04** | `TRIG` | `GPIO 32` | Output | Pulso trigger 10 µs |
| **HC-SR04** | `ECHO` | `GPIO 34` | **Input** | Solo entrada, vía divisor de tensión **1kΩ / 2kΩ** |
| **L298N** | `ENA` (PWM Izq) | `GPIO 25` | Output | Velocidad motor izquierdo |
| **L298N** | `IN1` (Izq A) | `GPIO 26` | Output | Dirección A motor izquierdo |
| **L298N** | `IN2` (Izq B) | `GPIO 27` | Output | Dirección B motor izquierdo |
| **L298N** | `IN3` (Der A) | `GPIO 16` | Output | Dirección A motor derecho |
| **L298N** | `IN4` (Der B) | `GPIO 17` | Output | Dirección B motor derecho |
| **L298N** | `ENB` (PWM Der) | `GPIO 33` | Output | Velocidad motor derecho |
| **Semáforo LED** | `Verde` | `GPIO 18` | Output | Estado normal |
| **Semáforo LED** | `Amarillo` | `GPIO 19` | Output | Advertencia preventiva |
| **Semáforo LED** | `Rojo` | `GPIO 23` | Output | Alerta / frenado de emergencia |
| **Buzzer Activo 5V** | `SIGNAL` | `GPIO 13` | Output | Señalización sonora local |

### Divisor de Tensión Obligatorio en `HC-SR04 ECHO`
```text
HC-SR04 ECHO (5V) ──[ 1kΩ ]──┬──> ESP32 GPIO 34 (≈ 3.33V, INPUT)
                             │
                           [ 2kΩ ]
                             │
                            GND
```

## Configuración Antes de Flashear
Editar en `include/config.h`:
- `WIFI_SSID`
- `WIFI_PASSWORD`
- `BACKEND_TELEMETRY_URL` (por defecto `http://192.168.1.100:3000/api/telemetry`)

## Compilación y Carga (PlatformIO)
```bash
cd firmware-esp32
pio run
pio run -t upload
pio device monitor
```
