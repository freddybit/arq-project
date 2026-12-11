export const API_ENDPOINTS = {
  STATE: '/state',
  EVENTS_STREAM: '/events/stream',
} as const;

export const SSE_EVENT_NAMES = {
  TELEMETRY: 'telemetry',
  WARNING: 'warning',
  ALERT: 'alert',
} as const;

export const MAX_ALERTS_HISTORY = 50;

export const DEFAULT_THRESHOLD_CONFIG = {
  warningThresholdDeg: 15.0,
  alertThresholdDeg: 30.0,
  gyroSpikeThreshold: 120.0,
} as const;

export const RECONNECT_CONFIG = {
  INITIAL_DELAY_MS: 1000,
  MAX_DELAY_MS: 15000,
  BACKOFF_MULTIPLIER: 2,
} as const;
