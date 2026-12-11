---
description: "Flujo obligatorio de desarrollo multi-agente en 3 fases (Implementación, Auditoría, Integración)"
---

# Proceso de Desarrollo por Fases

Este flujo es obligatorio para todo el ciclo de vida del proyecto y es dirigido por el **`orchestrator`**.

---

## Fase 1: Implementación por Capas
1. El **`orchestrator`** delega cada módulo del monorepo a su agente especialista respetando estrictamente `.agent/rules/project-context.md` y `.agent/rules/contracts.md`:
   - `firmware-esp32/` → **`agent-firmware`**
   - `backend-api/` → **`agent-backend`**
   - `app-control-ble/` → **`agent-app-control`**
   - `app-monitor-sse/` → **`agent-app-monitor`**
2. Ningún agente de implementación puede alterar contratos compartidos ni invadir carpetas ajenas a su capa.

---

## Fase 2: Auditoría Obligatoria por Supervisores
1. Al finalizar cada implementación, su supervisor correspondiente revisa el código generado:
   - `firmware-esp32/` → **`supervisor-firmware`**
   - `backend-api/` → **`supervisor-backend`**
   - `app-control-ble/` → **`supervisor-app-control`**
   - `app-monitor-sse/` → **`supervisor-app-monitor`**
2. Cada supervisor **debe responder únicamente** con:
   - `APPROVED` (si cumple el 100% de sus criterios y contratos), o
   - `CHANGES_REQUESTED` seguido de un checklist puntual y accionable de correcciones requeridas.
3. **Bloqueo de avance:** El **`orchestrator`** bloquea el paso a la Fase 3 hasta obtener los **4 dictámenes `APPROVED`** (uno por cada capa). Si algún supervisor responde `CHANGES_REQUESTED`, el `orchestrator` devuelve el checklist al `agent-*` correspondiente para su corrección y nueva auditoría.

---

## Fase 3: Validación de Integración Punta a Punta
1. Con los 4 `APPROVED` confirmados, el **`orchestrator`** verifica la coherencia integral entre las 4 capas:
   - Coincidencia exacta de **Device Name** y **UUIDs BLE** entre `firmware-esp32/` y `app-control-ble/`.
   - Coincidencia exacta de los **comandos UTF-8 de 1 byte** (`'F'`, `'B'`, `'L'`, `'R'`, `'S'`).
   - Coincidencia exacta de rutas, DTOs, payloads JSON y **CORS** entre `firmware-esp32/`, `app-control-ble/`, `app-monitor-sse/` y `backend-api/`.
   - Coincidencia exacta de los eventos SSE tipados (`telemetry`, `warning`, `alert`) entre `backend-api/` y `app-monitor-sse/`.
2. Finalmente, el **`orchestrator`** entrega los comandos exactos de compilación, pruebas y ejecución para cada capa del monorepo.
