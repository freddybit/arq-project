export type SystemStatus = 'OK' | 'WARNING' | 'ALERT';

export type AlertEventType = 'warning' | 'alert';

export type AlertReason =
  | 'WARNING_TILT'
  | 'CRITICAL_TILT'
  | 'GYRO_SPIKE'
  | 'EMERGENCY_BRAKE';

export type SseConnectionState =
  | 'DISCONNECTED'
  | 'CONNECTING'
  | 'CONNECTED'
  | 'RECONNECTING'
  | 'ERROR';

export type IncidentFilter = 'ALL' | 'ALERT' | 'WARNING';

export type BannerSeverity = 'NONE' | 'WARNING' | 'ALERT';

export interface TelemetryRecord {
  distanceCm: number;
  gyroX: number;
  gyroY: number;
  gyroZ: number;
  estimatedTiltDeg: number;
  emergencyBrake: boolean;
  timestamp: number;
}

export interface TelemetrySsePayload extends TelemetryRecord {
  status: SystemStatus;
  receivedAt: string;
}

export interface AlertRecord {
  id: number;
  type: AlertEventType;
  severity: 'WARNING' | 'ALERT';
  reasons: AlertReason[];
  message: string;
  timestamp: number;
  receivedAt: string;
  telemetry: TelemetryRecord;
}

export interface ThresholdConfig {
  warningThresholdDeg: number;
  alertThresholdDeg: number;
  gyroSpikeThreshold: number;
}

export interface SystemStateResponse {
  status: SystemStatus;
  latestTelemetry: TelemetryRecord | null;
  alerts: AlertRecord[];
  config: ThresholdConfig;
  alertCount: number;
  maxAlerts: number;
}
