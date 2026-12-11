---
trigger: always_on
description: "Contexto global y decisiones arquitectónicas inmutables del proyecto"
---

# Contexto del Proyecto y Decisiones Arquitectónicas (Inmutables)

## 1. Descripción del Proyecto
- **Nombre:** Prototipo a escala de Silla de Ruedas Eléctrica con Frenado Autónomo y Monitoreo de Inclinación.
- **Contexto:** Sistema embebido de bioingeniería (proyecto universitario de Arquitectura del Computador).

## 2. Hardware Real Disponible
- **Microcontrolador:** ESP32 (30 pines, USB-UART CH9102X, Wi-Fi + BLE).
- **Tracción y potencia:** Chasis 2WD, 2 motores TT, puente H **L298N**, 2 baterías 18650 en serie (7.4V–8.4V).
- **Sensores:**
  - Ultrasónico **HC-SR04** (alimentado a 5V; pin `ECHO` conectado mediante divisor de tensión 1kΩ / 2kΩ hacia 3.3V).
  - Giroscopio digital de 3 ejes **GY-50 (L3G4200D)** vía bus I2C (mide velocidad angular en °/s; integrar el ángulo de inclinación y/o evaluar picos de velocidad angular para detectar inclinación brusca o volcamiento).
- **Interfaz local:** Módulo semáforo LED (Verde, Amarillo, Rojo) y módulo buzzer activo de 5V.

## 3. Decisiones Arquitectónicas Inmutables
1. **Arquitectura Híbrida Desacoplada:**
   - **Plano de Control (baja latencia):** `app-control-ble/` ↔ `firmware-esp32/` directamente vía **BLE (Web Bluetooth API)**.
   - **Plano de Telemetría y Alertas (asíncrono):** `firmware-esp32/` → `backend-api/` vía **HTTP POST (Wi-Fi)** → `app-monitor-sse/` vía **SSE (Server-Sent Events)**.
2. **Evaluación Dual de Umbrales:**
   - **Hardware (ESP32):** Seguridad determinista local (frenado autónomo ante obstáculos y alerta sonora/visual local sin depender de la conexión Wi-Fi).
   - **Backend (NestJS):** Evalúa los datos del GY-50 recibidos en telemetría contra umbrales configurables en vivo por REST (`warningThresholdDeg`, `alertThresholdDeg`, `gyroSpikeThreshold`) para emitir eventos `warning` o `alert` por SSE.
3. **Persistencia (KISS / YAGNI):**
   - **Estado en memoria (RAM)** en el backend: último estado de telemetría, configuración de umbrales activos e historial circular de las últimas **50 alertas**.
   - **Sin base de datos externa.**
4. **Stack Tecnológico por Capa:**
   - `firmware-esp32/`: **C++ (Arduino Framework / PlatformIO)** para ESP32.
   - `backend-api/`: **NestJS (TypeScript)**, arquitectura por capas con patrón **MSC (Model-Service-Controller)** y DTOs validados.
   - `app-control-ble/` y `app-monitor-sse/`: **Angular 21** (Standalone Components, Signals, Feature-Driven Architecture, Atomic Design, **CSS puro con scope de componente**, **SIN librerías externas de UI** como Angular Material, PrimeNG, Tailwind, Bootstrap, etc.).
