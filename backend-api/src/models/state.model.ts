import { AlertRecord, SystemStatus, TelemetryRecord } from './alert.model';
import { ThresholdConfig } from './config.model';

export const MAX_ALERTS_HISTORY = 50;

export interface SystemStateResponse {
  status: SystemStatus;
  latestTelemetry: TelemetryRecord | null;
  alerts: AlertRecord[];
  config: ThresholdConfig;
  alertCount: number;
  maxAlerts: number;
}

export interface TelemetryIngestionResult {
  status: SystemStatus;
  telemetry: TelemetryRecord;
  alert: AlertRecord | null;
}
