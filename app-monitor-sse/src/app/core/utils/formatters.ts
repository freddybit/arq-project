import { AlertReason } from '../models/monitor.model';

const REASON_LABELS: Record<AlertReason, string> = {
  EMERGENCY_BRAKE: 'Freno de emergencia',
  CRITICAL_TILT: 'Inclinación crítica',
  GYRO_SPIKE: 'Pico angular MPU6050',
  WARNING_TILT: 'Inclinación preventiva',
};

export function formatAlertReason(reason: AlertReason): string {
  return REASON_LABELS[reason] ?? reason;
}

export function formatTimeIso(isoString: string | null): string {
  if (!isoString) {
    return '—';
  }
  const date = new Date(isoString);
  if (Number.isNaN(date.getTime())) {
    return '—';
  }
  return date.toLocaleTimeString('es-ES', {
    hour: '2-digit',
    minute: '2-digit',
    second: '2-digit',
  });
}
