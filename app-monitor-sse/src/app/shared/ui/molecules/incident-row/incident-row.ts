import { ChangeDetectionStrategy, Component, computed, input } from '@angular/core';
import { AlertRecord } from '../../../../core/models/monitor.model';
import { formatAlertReason, formatTimeIso } from '../../../../core/utils/formatters';

@Component({
  selector: 'app-incident-row',
  standalone: true,
  templateUrl: './incident-row.html',
  styleUrl: './incident-row.css',
  changeDetection: ChangeDetectionStrategy.OnPush,
})
export class IncidentRowComponent {
  readonly incident = input.required<AlertRecord>();

  readonly isAlert = computed(() => this.incident().severity === 'ALERT');
  readonly badgeLabel = computed(() => (this.isAlert() ? 'ALERTA' : 'AVISO'));
  readonly formattedTime = computed(() => formatTimeIso(this.incident().receivedAt));
  readonly reasonLabels = computed(() =>
    this.incident().reasons.map(formatAlertReason),
  );
  readonly peakGyro = computed(() => {
    const t = this.incident().telemetry;
    return Math.max(Math.abs(t.gyroX), Math.abs(t.gyroY), Math.abs(t.gyroZ));
  });
}
