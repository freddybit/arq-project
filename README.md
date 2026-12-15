# Prototipo de Silla de Ruedas Eléctrica — Monorepo Integrado

Prototipo a escala de **Silla de Ruedas Eléctrica con Frenado Autónomo y Monitoreo de Inclinación** basado en una arquitectura híbrida desacoplada:

- **Plano de Control (baja latencia):** `app-control-ble/` ↔ `firmware-esp32/` directamente mediante **Web Bluetooth API (BLE GATT)**.
- **Plano de Telemetría y Alertas (asíncrono):** `firmware-esp32/` → `backend-api/` vía **HTTP POST (Wi-Fi)** → `app-monitor-sse/` vía **Server-Sent Events (SSE)**.

---

## Componentes y Puertos

| Capa | Directorio | Stack Tecnológico | Puerto Local | Rol |
|---|---|---|---|---|
| **Firmware (Unificado Arduino IDE)** | `firmware-esp32/silla-ruedas-completa/silla-ruedas-completa.ino` | C++ (Arduino IDE para ESP32, BLEDevice + Wire + WiFi/HTTP) | N/A (ESP32 30 pines) | Código unificado basado en las pruebas de Manuel Antias: motores L298N, frenado autónomo HC-SR04, inclinación/giroscopio **MPU6050 (I2C 0x68)**, semáforo LED + buzzer y telemetría HTTP en Core 0 |
| **Backend API** | `backend-api/` | NestJS (TypeScript, patrón MSC, estado en RAM) | **`3000`** | Ingesta de telemetría, evaluación de umbrales en vivo, historial circular (50 alertas) y stream SSE |
| **App 1 — Control BLE** | `app-control-ble/` | Angular 21 (Standalone, Signals, CSS puro) | **`4200`** | Conducción en tiempo real ("hombre muerto") por BLE y ajuste en vivo de umbrales (`PATCH /api/config`) |
| **App 2 — Monitor SSE** | `app-monitor-sse/` | Angular 21 (Standalone, Signals, CSS puro) | **`4201`** | Dashboard de telemetría en tiempo real por SSE, semáforo visual y bitácora de hasta 50 incidentes |

---

## Contratos Técnicos Verificados

### 1. BLE GATT (`firmware-esp32/` ↔ `app-control-ble/`)
- **Device Name:** `Wheelchair-ESP32`
- **Service UUID:** `4fafc201-1fb5-459e-8fcc-c5c9c331914b`
- **Control Characteristic UUID (`WRITE` / `WRITE_NR`):** `beb5483e-36e1-4688-b7f5-ea07361b26a8`
- **Comandos UTF-8 (1 byte):** `F` (Avanzar), `B` (Retroceder), `L` (Izquierda), `R` (Derecha), `S` (Detener / Frenado inmediato)

### 2. REST & CORS (`backend-api/`)
- **Base URL:** `http://localhost:3000/api` (escucha en `0.0.0.0:3000`, CORS habilitado para `http://localhost:4200` y `http://localhost:4201`)
- **`POST /api/telemetry`:** `{ distanceCm, gyroX, gyroY, gyroZ, estimatedTiltDeg, emergencyBrake, timestamp }`
- **`GET /api/state`:** Última telemetría recibida, estado global (`OK` | `WARNING` | `ALERT`), umbrales activos e historial circular de hasta **50** alertas.
- **`GET /api/config` / `PATCH /api/config`:** `{ warningThresholdDeg, alertThresholdDeg, gyroSpikeThreshold }` (por defecto `15.0`, `30.0`, `120.0`; validación: `1..90`, `1..90`, `1..2000` y `warningThresholdDeg < alertThresholdDeg`).

### 3. Stream SSE (`backend-api/` → `app-monitor-sse/`)
- **`GET /api/events/stream`** (`text/event-stream`) con eventos tipados:
  - `telemetry`: emitido en cada `POST /api/telemetry`.
  - `warning`: emitido cuando la inclinación alcanza `warningThresholdDeg` sin llegar a nivel crítico.
  - `alert`: emitido cuando se activa `emergencyBrake`, `abs(estimatedTiltDeg) >= alertThresholdDeg` o pico angular `>= gyroSpikeThreshold`.

---

## Cómo Levantar el Sistema (3 Terminales)

Abre **3 terminales independientes** desde la raíz del repositorio (`arq-project/`).

### Terminal 1 — Backend API (Puerto `3000`)
```bash
cd backend-api
npm install
npm run start:dev
```
Para ejecución en modo producción:
```bash
cd backend-api
npm run build
npm run start:prod
```
- API disponible en: `http://localhost:3000/api` (escucha en todas las interfaces `0.0.0.0:3000` para aceptar peticiones del ESP32 en la red local).

### Terminal 2 — App 1: Control BLE (Puerto `4200`)
```bash
cd app-control-ble
npm install
npm start
```
*(El script `"start"` ejecuta `ng serve --port 4200`).*
- Abre **`http://localhost:4200`** en **Google Chrome**, **Microsoft Edge** u **Opera** (`localhost` provee contexto seguro requerido por Web Bluetooth API).

### Terminal 3 — App 2: Monitor SSE (Puerto `4201`)
```bash
cd app-monitor-sse
npm install
npm start
```
*(El script `"start"` ejecuta `ng serve --port 4201`).*
- Abre **`http://localhost:4201`** en tu navegador para visualizar el semáforo de estado, métricas en vivo y registro de alertas.

---

## Firmware ESP32 (`firmware-esp32/`)

### Pinout Definitivo (ESP32 de 30 Pines — CH9102X)

| Subsistema | Señal | GPIO | Dirección | Notas |
|---|---|---|---|---|
| **MPU6050 (I2C 0x68)** | `SDA` | `GPIO 21` | I2C I/O | Bus I2C por defecto (3.3V) |
| **MPU6050 (I2C 0x68)** | `SCL` | `GPIO 22` | I2C Out | Bus I2C por defecto (3.3V) |
| **HC-SR04** | `TRIG` | `GPIO 32` | Output | Pulso trigger de 10 µs |
| **HC-SR04** | `ECHO` | `GPIO 34` | **Input** | Solo entrada; conectar mediante divisor de tensión **1kΩ / 2kΩ** |
| **L298N** | `ENA` (PWM Izq) | `GPIO 25` | Output (PWM) | Velocidad motor izquierdo (LEDC) |
| **L298N** | `IN1` (Izq A) | `GPIO 26` | Output | Dirección A motor izquierdo |
| **L298N** | `IN2` (Izq B) | `GPIO 27` | Output | Dirección B motor izquierdo |
| **L298N** | `IN3` (Der A) | `GPIO 16` | Output | Dirección A motor derecho |
| **L298N** | `IN4` (Der B) | `GPIO 17` | Output | Dirección B motor derecho |
| **L298N** | `ENB` (PWM Der) | `GPIO 33` | Output (PWM) | Velocidad motor derecho (LEDC) |
| **Semáforo LED** | `Verde` | `GPIO 18` | Output | Estado normal / seguro |
| **Semáforo LED** | `Amarillo` | `GPIO 19` | Output | Estado preventivo / warning |
| **Semáforo LED** | `Rojo` | `GPIO 23` | Output | Estado crítico / frenado de emergencia |
| **Buzzer Activo 5V** | `SIGNAL` | `GPIO 13` | Output | Señalización sonora local (`BUZZER_ACTIVE_HIGH = true`) |

#### Divisor de Tensión Obligatorio (`HC-SR04 ECHO` → `GPIO 34`)
El pin `ECHO` del HC-SR04 entrega 5V y el ESP32 tolera máximo 3.3V en sus GPIO (`GPIO 34` es exclusivamente entrada):

```text
HC-SR04 ECHO (5V) ──[ 1kΩ ]──┬──> ESP32 GPIO 34 (≈ 3.33V, INPUT)
                             │
                           [ 2kΩ ]
                             │
                            GND
```

### Opción Recomendada — Sketch Unificado para Arduino IDE (`silla-ruedas-completa.ino`)
Usa el archivo unificado basado en el código probado en hardware real de Manuel Antias (`tests/proyecto-antias-fernandez/`):

- **Archivo:** `firmware-esp32/silla-ruedas-completa/silla-ruedas-completa.ino`
- **Variables a editar antes de subir** (parte superior del `.ino`):
  ```cpp
  const bool  ENABLE_WIFI_TELEMETRY = true;
  const char* WIFI_SSID             = "TU_WIFI_SSID";
  const char* WIFI_PASSWORD         = "TU_WIFI_PASSWORD";
  const char* BACKEND_TELEMETRY_URL = "http://192.168.1.100:3000/api/telemetry";
  ```
- **Ajuste obligatorio en Arduino IDE (BLE + Wi-Fi juntos):**
  - **Tools → Partition Scheme → `Huge APP (3MB No OTA/1MB SPIFFS)`** (o `Minimal SPIFFS`).
- **Comportamiento real del hardware:**
  - **HC-SR04:** freno autónomo `≤ 25 cm` (libera en `≥ 30 cm`, bloquea `'F'` permitiendo `'B'`, `'L'` y `'R'`), precaución amarilla `≤ 45 cm`.
  - **MPU6050:** calibra posición plana al iniciar (`0.0°`), precaución amarilla `≥ 15°`, alerta roja + buzzer `≥ 30°`, y envía velocidad angular `gyroX/Y/Z` al backend.

### Opción Alternativa — PlatformIO (`firmware-esp32/`)
Edita las líneas 48–50 de `firmware-esp32/include/config.h`:

```cpp
// Configuración Wi-Fi y Backend REST (contracts.md)
constexpr const char* WIFI_SSID = "YOUR_WIFI_SSID";
constexpr const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
constexpr const char* BACKEND_TELEMETRY_URL = "http://192.168.1.100:3000/api/telemetry";
```

- **`Config::WIFI_SSID`**: Nombre de tu red Wi-Fi (2.4 GHz).
- **`Config::WIFI_PASSWORD`**: Contraseña de tu red Wi-Fi.
- **`Config::BACKEND_TELEMETRY_URL`**: Reemplaza `192.168.1.100` por la IPv4 local del PC donde corre `backend-api` (en Windows puedes consultarla ejecutando `ipconfig` en PowerShell/CMD).

### Compilación y Carga (PlatformIO)
```bash
cd firmware-esp32
pio run
pio run -t upload
pio device monitor
```

---

## Simulación con `curl` (Probar App 2 sin ESP32 Conectado)

Con `backend-api` corriendo en el puerto `3000` y `app-monitor-sse` abierta en `http://localhost:4201`, ejecuta los siguientes comandos para simular telemetría en los tres estados (`OK`, `WARNING`, `ALERT`).

### Opción A — Bash / Git Bash / macOS / Linux

#### 1. Estado `OK` (operación normal)
```bash
curl -s -X POST http://localhost:3000/api/telemetry \
  -H "Content-Type: application/json" \
  -d '{"distanceCm":120.5,"gyroX":0.8,"gyroY":1.2,"gyroZ":0.3,"estimatedTiltDeg":4.5,"emergencyBrake":false,"timestamp":1733870000}'
```

#### 2. Estado `WARNING` (inclinación preventiva `20.5° >= 15.0°` → emite `telemetry` + `warning`)
```bash
curl -s -X POST http://localhost:3000/api/telemetry \
  -H "Content-Type: application/json" \
  -d '{"distanceCm":42.0,"gyroX":2.1,"gyroY":14.5,"gyroZ":0.9,"estimatedTiltDeg":20.5,"emergencyBrake":false,"timestamp":1733870010}'
```

#### 3. Estado `ALERT` (freno autónomo + inclinación crítica + pico angular → emite `telemetry` + `alert`)
```bash
curl -s -X POST http://localhost:3000/api/telemetry \
  -H "Content-Type: application/json" \
  -d '{"distanceCm":18.0,"gyroX":5.4,"gyroY":135.0,"gyroZ":3.2,"estimatedTiltDeg":36.0,"emergencyBrake":true,"timestamp":1733870020}'
```

### Opción B — Windows PowerShell (`curl.exe`)

#### 1. Estado `OK`
```powershell
curl.exe -s -X POST http://localhost:3000/api/telemetry -H "Content-Type: application/json" -d '{\"distanceCm\":120.5,\"gyroX\":0.8,\"gyroY\":1.2,\"gyroZ\":0.3,\"estimatedTiltDeg\":4.5,\"emergencyBrake\":false,\"timestamp\":1733870000}'
```

#### 2. Estado `WARNING`
```powershell
curl.exe -s -X POST http://localhost:3000/api/telemetry -H "Content-Type: application/json" -d '{\"distanceCm\":42.0,\"gyroX\":2.1,\"gyroY\":14.5,\"gyroZ\":0.9,\"estimatedTiltDeg\":20.5,\"emergencyBrake\":false,\"timestamp\":1733870010}'
```

#### 3. Estado `ALERT`
```powershell
curl.exe -s -X POST http://localhost:3000/api/telemetry -H "Content-Type: application/json" -d '{\"distanceCm\":18.0,\"gyroX\":5.4,\"gyroY\":135.0,\"gyroZ\":3.2,\"estimatedTiltDeg\":36.0,\"emergencyBrake\":true,\"timestamp\":1733870020}'
```

### Comandos Útiles de Diagnóstico REST / SSE
```bash
# Consultar estado actual e historial circular (últimas 50 alertas)
curl -s http://localhost:3000/api/state

# Consultar umbrales activos
curl -s http://localhost:3000/api/config

# Actualizar umbrales en vivo (ejemplo parcial)
curl -s -X PATCH http://localhost:3000/api/config \
  -H "Content-Type: application/json" \
  -d '{"warningThresholdDeg":12.0,"alertThresholdDeg":25.0,"gyroSpikeThreshold":100.0}'

# Escuchar el stream SSE directamente en terminal
curl -N http://localhost:3000/api/events/stream
```
*(En Windows PowerShell, usa `curl.exe` en lugar de `curl` y escapa las comillas internas con `\"` como en la Opción B).*
