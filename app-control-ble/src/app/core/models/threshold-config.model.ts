export interface ThresholdConfig {
  warningThresholdDeg: number;
  alertThresholdDeg: number;
  gyroSpikeThreshold: number;
}

export type PartialThresholdConfig = Partial<ThresholdConfig>;

export const DEFAULT_THRESHOLD_CONFIG: Readonly<ThresholdConfig> = {
  warningThresholdDeg: 15.0,
  alertThresholdDeg: 30.0,
  gyroSpikeThreshold: 120.0,
};

export const THRESHOLD_LIMITS = {
  MIN_ANGLE_DEG: 1,
  MAX_ANGLE_DEG: 90,
  MIN_GYRO_SPIKE: 1,
  MAX_GYRO_SPIKE: 2000,
} as const;
