export type SystemStatus = 'OK' | 'WARNING' | 'ALERT';

export type AlertEventType = 'warning' | 'alert';

export type AlertReason =
  | 'WARNING_TILT'
  | 'CRITICAL_TILT'
  | 'GYRO_SPIKE'
  | 'EMERGENCY_BRAKE';

export interface TelemetryRecord {
  distanceCm: number;
  gyroX: number;
  gyroY: number;
  gyroZ: number;
  estimatedTiltDeg: number;
  emergencyBrake: boolean;
  timestamp: number;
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
