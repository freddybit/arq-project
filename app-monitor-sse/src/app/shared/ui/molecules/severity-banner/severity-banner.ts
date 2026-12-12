import { ChangeDetectionStrategy, Component, computed, input } from '@angular/core';
import {
  AlertRecord,
  BannerSeverity,
  TelemetryRecord,
} from '../../../../core/models/monitor.model';
import { formatAlertReason, formatTimeIso } from '../../../../core/utils/formatters';

@Component({
  selector: 'app-severity-banner',
  standalone: true,
  templateUrl: './severity-banner.html',
  styleUrl: './severity-banner.css',
  changeDetection: ChangeDetectionStrategy.OnPush,
})
export class SeverityBannerComponent {
  readonly severity = input.required<BannerSeverity>();
  readonly alert = input<AlertRecord | null>(null);
  readonly emergencyBrake = input<boolean>(false);
  readonly telemetry = input<TelemetryRecord | null>(null);

  readonly reasonLabels = computed(() => {
    const reasons = this.alert()?.reasons ?? [];
    if (reasons.length > 0) {
      return reasons.map(formatAlertReason);
    }
    if (this.emergencyBrake()) {
      return ['Freno de emergencia'];
    }
    return [];
  });

  readonly formattedTime = computed(() =>
    formatTimeIso(this.alert()?.receivedAt ?? null),
  );

  readonly peakGyroText = computed(() => {
    const t = this.telemetry() ?? this.alert()?.telemetry ?? null;
    if (!t) {
      return '—';
    }
    const peak = Math.max(Math.abs(t.gyroX), Math.abs(t.gyroY), Math.abs(t.gyroZ));
    return `${peak.toFixed(1)} °/s`;
  });

  readonly summaryMessage = computed(() => {
    const alertMsg = this.alert()?.message;
    if (alertMsg) {
      return alertMsg;
    }
    if (this.emergencyBrake()) {
      const dist = this.telemetry()?.distanceCm;
      return dist !== undefined
        ? `Freno autónomo de emergencia activado por obstáculo a ${dist.toFixed(1)} cm.`
        : 'Freno autónomo de emergencia activado por el ESP32.';
    }
    if (this.severity() === 'WARNING') {
      return 'Inclinación en zona preventiva. Supervise la estabilidad de la silla.';
    }
    return 'Sensores dentro de rango seguro. Sin avisos ni alertas activas.';
  });
}
