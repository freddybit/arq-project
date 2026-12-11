export interface ThresholdConfig {
  warningThresholdDeg: number;
  alertThresholdDeg: number;
  gyroSpikeThreshold: number;
}

export const DEFAULT_THRESHOLD_CONFIG: Readonly<ThresholdConfig> = {
  warningThresholdDeg: 15.0,
  alertThresholdDeg: 30.0,
  gyroSpikeThreshold: 120.0,
};
