---
trigger: always_on
description: "Contratos técnicos compartidos (BLE, REST, SSE) — Fuente única de verdad"
---

# Contratos Técnicos Compartidos (Fuente Única de Verdad)

> **Regla estricta:** Ningún agente ni supervisor puede modificar nombres de campos, rutas, UUIDs, comandos o formatos de eventos aquí definidos sin aprobación explícita del **Orquestador**.

---

## A. Contrato BLE (`firmware-esp32` ↔ `app-control-ble`)

- **Device Name:** `Wheelchair-ESP32`
- **Service UUID:** `4fafc201-1fb5-459e-8fcc-c5c9c331914b`
- **Control Characteristic UUID (`Write` / `WriteWithoutResponse`):** `beb5483e-36e1-4688-b7f5-ea07361b26a8`
- **Comandos UTF-8 (1 byte):**
  - `'F'` — Avanzar (Forward)
  - `'B'` — Retroceder (Backward)
  - `'L'` — Girar a la izquierda (Left)
  - `'R'` — Girar a la derecha (Right)
  - `'S'` — Detener (Stop / Frenado inmediato)

---

## B. Contrato REST (`firmware-esp32` / Apps ↔ `backend-api`)

### 1. `POST /api/telemetry`
Enviado por el ESP32 cada 300–500 ms (o de forma inmediata ante un evento de emergencia).

**Payload JSON:**
```json
{
  "distanceCm": 45.2,
  "gyroX": 1.2,
  "gyroY": 18.5,
  "gyroZ": 0.4,
  "estimatedTiltDeg": 15.0,
  "emergencyBrake": false,
  "timestamp": 1733870000
}
```

### 2. `GET /api/state`
Retorna el último estado de telemetría recibido y el historial circular de las últimas **50 alertas** almacenadas en RAM.

### 3. `GET /api/config` y `PATCH /api/config`
Consulta o actualiza en vivo los umbrales de evaluación en el backend.

**Payload JSON:**
```json
{
  "warningThresholdDeg": 15.0,
  "alertThresholdDeg": 30.0,
  "gyroSpikeThreshold": 120.0
}
```
*(En `PATCH /api/config` los campos pueden enviarse de forma parcial o completa, validados por DTO).*

---

## C. Contrato SSE (`backend-api` → `app-monitor-sse`)

### `GET /api/events/stream`
Flujo continuo Server-Sent Events (`text/event-stream`) con eventos tipados (`event:`):

- **`telemetry`**: Emitido con cada actualización de telemetría procesada (incluye estado actual y métricas del sensor).
- **`warning`**: Emitido cuando la inclinación o velocidad angular supera el umbral preventivo (`warningThresholdDeg`) sin alcanzar el umbral crítico.
- **`alert`**: Emitido cuando se supera el umbral crítico (`alertThresholdDeg`), se detecta un pico brusco (`gyroSpikeThreshold`) o se activa `emergencyBrake`.
