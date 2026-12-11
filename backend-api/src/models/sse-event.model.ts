import { AlertRecord, SystemStatus, TelemetryRecord } from './alert.model';

export type SseEventType = 'telemetry' | 'warning' | 'alert';

export interface TelemetrySsePayload extends TelemetryRecord {
  status: SystemStatus;
  receivedAt: string;
}

export type AlertSsePayload = AlertRecord;
