# Estado del Proyecto — Monorepo Silla de Ruedas Eléctrica

## Resumen por Capas

| Capa | Directorio | Estado | Notas |
|---|---|---|---|
| **Capa 1 (Firmware)** | `firmware-esp32/` | **APPROVED** | Implementado por `agent-firmware` y aprobado por `supervisor-firmware` (`2026-12-10`). |
| **Capa 2 (Backend)** | `backend-api/` | **APPROVED** | Implementado por `agent-backend` y aprobado por `supervisor-backend` (`2026-12-10`). Puerto `3000`. |
| **Capa 3 (App Control BLE)** | `app-control-ble/` | **APPROVED** | Implementado (rol `agent-app-control`) y aprobado por `supervisor-app-control` (`2026-12-10`). Puerto `4200`. |
| **Capa 4 (App Monitor SSE)** | `app-monitor-sse/` | **APPROVED** | Implementado (rol `agent-app-monitor`) y aprobado por `supervisor-app-monitor` (`2026-12-10`). Puerto `4201`. |

---

## Capa 1 (Firmware): APPROVED

### Pinout Final Asignado (ESP32 de 30 Pines — CH9102X)

| Subsistema | Señal | GPIO | Dirección | Notas |
|---|---|---|---|---|
| **GY-50 (L3G4200D)** | `SDA` | `GPIO 21` | I2C I/O | Bus I2C por defecto (3.3V) |
| **GY-50 (L3G4200D)** | `SCL` | `GPIO 22` | I2C Out | Bus I2C por defecto (3.3V) |
| **HC-SR04** | `TRIG` | `GPIO 32` | Output | Pulso trigger 10 µs |
| **HC-SR04** | `ECHO` | `GPIO 34` | **Input** | **Solo entrada.** Conectado vía divisor de tensión **1kΩ / 2kΩ** (5V → 3.3V) |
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

### Divisor de Tensión Obligatorio (`HC-SR04 ECHO` → `GPIO 34`)
```text
HC-SR04 ECHO (5V) ──[ 1kΩ ]──┬──> ESP32 GPIO 34 (≈ 3.33V, INPUT)
                             │
                           [ 2kΩ ]
                             │
                            GND
```

### Contratos Verificados
- **BLE GATT:** Device Name `Wheelchair-ESP32`, Service UUID `4fafc201-1fb5-459e-8fcc-c5c9c331914b`, Control Characteristic UUID `beb5483e-36e1-4688-b7f5-ea07361b26a8`, comandos `'F'`, `'B'`, `'L'`, `'R'`, `'S'`.
- **REST Telemetría:** `POST /api/telemetry` cada 400 ms (o inmediato ante flanco de `emergencyBrake`) con payload `{ distanceCm, gyroX, gyroY, gyroZ, estimatedTiltDeg, emergencyBrake, timestamp }`.
- **Ejecución:** FreeRTOS dual-core (`TaskControlSafety` en Core 1 a 50 Hz, `TaskTelemetryHttp` en Core 0), cero `delay()` ni `pulseIn()` bloqueantes, `WiFi.setSleep(WIFI_PS_MIN_MODEM)` y NimBLE-Arduino.

---

## Capa 2 (Backend): APPROVED

### Configuración de Red y Servidor
- **Puerto configurado:** `3000` (`process.env.PORT ?? 3000`), escuchando en `0.0.0.0` bajo prefijo global `/api` (`http://0.0.0.0:3000/api`).
- **CORS:** Habilitado (`origin: true`, métodos `GET`, `POST`, `PATCH`, `OPTIONS`) para los frontends Angular (`app-control-ble/` y `app-monitor-sse/`).
- **Validación Global:** `ValidationPipe` con `whitelist: true`, `forbidNonWhitelisted: true`, `transform: true` y `enableImplicitConversion: false`.

### Arquitectura y Estado en RAM
- **Patrón MSC (Model-Service-Controller):**
  - `src/models/`: Modelos (`config.model.ts`, `alert.model.ts`, `state.model.ts`, `sse-event.model.ts`) y DTOs validados (`TelemetryDto`, `UpdateConfigDto`).
  - `src/services/`: `StateStoreService` (RAM pura sin BD ni ORM + buffer circular fijo de **50 alertas**), `EventsService` (`Subject<MessageEvent>` compartido con `takeUntil` + `finalize` y `OnModuleDestroy`), `TelemetryService` (evaluación de umbrales y emisión de eventos).
  - `src/controllers/`: `TelemetryController`, `ConfigController`, `EventsController`.
- **Umbrales por defecto:** `warningThresholdDeg: 15.0`, `alertThresholdDeg: 30.0`, `gyroSpikeThreshold: 120.0`.

### Contratos y Verificaciones
- **REST:** `POST /api/telemetry`, `GET /api/state`, `GET /api/config`, `PATCH /api/config`.
- **SSE:** `GET /api/events/stream` emitiendo eventos tipados `telemetry`, `warning` y `alert`, con limpieza automática de suscripción al cerrar la conexión del cliente (`req.once('close')` + `req.off('close')`).
- **Build & Runtime:** Compilación limpia (`npm.cmd run build` → `dist/main.js`) y verificación end-to-end HTTP/SSE aprobadas antes de la auditoría de `supervisor-backend`.

---

## Capa 3 (App Control BLE): APPROVED

### Configuración de Red y Puerto
- **Puerto asignado:** `4200` (configurado en `app-control-ble/angular.json` y `"start": "ng serve --port 4200"` en `app-control-ble/package.json`).
- **Backend REST destino:** `http://localhost:3000/api` (`src/environments/environment.ts` → `GET /api/config`, `PATCH /api/config`).

### Arquitectura y Stack Angular 21
- **Stack estricto:** Angular 21 (`@angular/core@^21.1.0`), componentes **Standalone**, gestión reactiva con **Signals** (`signal`, `computed`, `effect`, `input`, `output`), **Feature-Driven Architecture** y **Atomic Design** (`atoms`, `molecules`, `organisms`, `pages`), **CSS puro con scope de componente** (ViewEncapsulation por defecto) y **cero librerías UI externas**.
- **Estructura principal (`app-control-ble/src/`):**
  - `app/core/`: constantes de contratos (`contracts.constants.ts`), tipos Web Bluetooth (`web-bluetooth.d.ts`), modelos (`ble-control.model.ts`, `threshold-config.model.ts`), `BleControlService` y `ConfigApiService`.
  - `app/shared/ui/`: átomos (`status-badge`, `action-button`, `number-field`) y moléculas (`alert-banner`, `command-indicator`).
  - `app/features/`: organismos `ble-connection-bar`, `drive-pad` y `threshold-config-panel`.
  - `app/pages/control-console/`: `ControlConsolePage` renderizada desde `App`.

### Contratos BLE / REST y Seguridad Hombre Muerto
- **BLE GATT:** Device Name `Wheelchair-ESP32`, Service UUID `4fafc201-1fb5-459e-8fcc-c5c9c331914b`, Characteristic UUID `beb5483e-36e1-4688-b7f5-ea07361b26a8`, comandos UTF-8 de 1 byte (`'F'`, `'B'`, `'L'`, `'R'`, `'S'`) con cola serializada prioritaria para `'S'` y manejo de errores (`UNSUPPORTED`, `CANCELLED`, `PERMISSION_DENIED`, `CONNECTION_FAILED`, `DISCONNECTED`, `WRITE_FAILED`).
- **Seguridad Hombre Muerto (`DrivePadComponent`):** Envío inmediato de `'S'` en `pointerup`, `pointercancel`, `pointerleave`, `lostpointercapture`, `keyup`, `window:blur`, `document:visibilitychange` (`document.hidden`), `DestroyRef.onDestroy` y botón dedicado STOP (`Space`/`Escape`), ignorando `event.repeat` y campos editables.
- **Configuración REST (`ThresholdConfigPanelComponent`):** Integración con `GET /api/config` y `PATCH /api/config` para `warningThresholdDeg`, `alertThresholdDeg` y `gyroSpikeThreshold` con validación local alineada al DTO del backend.
- **Build:** Compilación limpia (`npm.cmd run build` → `dist/app-control-ble`, código de salida `0`) y dictamen **`APPROVED`** emitido por `supervisor-app-control`.

---

## Capa 4 (App Monitoreo SSE): APPROVED

### Configuración de Red y Puerto
- **Puerto asignado:** `4201` (configurado en `app-monitor-sse/angular.json` y `"start": "ng serve --port 4201"` en `app-monitor-sse/package.json`).
- **Backend REST / SSE destino:** `http://localhost:3000/api` (`src/environments/environment.ts` → `GET /api/state`, `GET /api/events/stream`).

### Arquitectura y Stack Angular 21
- **Stack estricto:** Angular 21 (`@angular/core@^21.1.0`), componentes **Standalone**, estado reactivo con **Signals** (`signal`, `computed`, `input`, `output`), **Feature-Driven Architecture** y **Atomic Design** (`atoms`, `molecules`, `features`, `pages`), **CSS puro con scope de componente** y **cero librerías UI externas**.
- **Estructura principal (`app-monitor-sse/src/`):**
  - `app/core/`: constantes de contratos (`contracts.constants.ts`), modelos (`monitor.model.ts`), utilidades (`formatters.ts`) y `TelemetryMonitorService`.
  - `app/shared/ui/`: átomos (`status-pill`, `action-button`, `metric-card`) y moléculas (`severity-banner`, `incident-row`).
  - `app/features/`: organismos `connection-header`, `traffic-light-panel`, `telemetry-metrics-grid` e `incident-log-panel`.
  - `app/pages/monitor-dashboard/`: `MonitorDashboardPage` renderizada desde `App`.

### Contratos SSE / REST, Ciclo de Vida y Diferenciación Visual
- **Sincronización y Stream SSE:** Sincronización inicial y tras reconexión mediante `GET /api/state`; conexión `EventSource` a `GET /api/events/stream` escuchando eventos tipados `telemetry`, `warning` y `alert` con buffer de hasta **50 incidentes**.
- **Reconexión y Limpieza Segura:** Reconexión automática con backoff exponencial acotado (1s → 15s), cierre inmediato de la instancia previa de `EventSource` antes de abrir una nueva y limpieza garantizada de `EventSource`, listeners, timers y suscripciones HTTP en `DestroyRef.onDestroy` (`TelemetryMonitorService` y `MonitorDashboardPage`).
- **Diferenciación Visual:** Semáforo físico CSS (`OK` verde, `WARNING` ámbar, `ALERT` rojo) y `SeverityBannerComponent` diferenciado (`ALERTA CRÍTICA` roja con pulso y badge de freno autónomo vs. `AVISO PREVENTIVO` ámbar con borde discontinuo vs. estado `OK` verde).
- **Build:** Compilación limpia (`npm.cmd run build` → `dist/app-monitor-sse`, código de salida `0`) y dictamen **`APPROVED`** emitido por `supervisor-app-monitor`.

---

## Fase 3 (Integración Punta a Punta): COMPLETED

- **Verificación cruzada (`2026-12-10`):** Contratos BLE (`Wheelchair-ESP32`, Service/Characteristic UUIDs y comandos `'F'`, `'B'`, `'L'`, `'R'`, `'S'`), REST (`POST /api/telemetry`, `GET /api/state`, `GET/PATCH /api/config`), SSE (`GET /api/events/stream` con eventos `telemetry`, `warning`, `alert`) y CORS (`4200` / `4201` → `3000`) validados sin desajustes ni colisiones.
- **Entrega final:** `README.md` creado en la raíz del monorepo con puertos y comandos de arranque, tabla de pinout del ESP32, variables de `firmware-esp32/include/config.h` y comandos `curl` para simular estados `OK`, `WARNING` y `ALERT`.
