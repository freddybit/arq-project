import { ChangeDetectionStrategy, Component, computed, input } from '@angular/core';
import { TelemetryRecord, ThresholdConfig } from '../../core/models/monitor.model';
import {
  MetricCardComponent,
  MetricSeverity,
} from '../../shared/ui/atoms/metric-card/metric-card';

@Component({
  selector: 'app-telemetry-metrics-grid',
  standalone: true,
  imports: [MetricCardComponent],
  templateUrl: './telemetry-metrics-grid.html',
  styleUrl: './telemetry-metrics-grid.css',
  changeDetection: ChangeDetectionStrategy.OnPush,
})
export class TelemetryMetricsGridComponent {
  readonly telemetry = input<TelemetryRecord | null>(null);
  readonly config = input.required<ThresholdConfig>();
  readonly absTiltDeg = input<number>(0);
  readonly peakGyroDps = input<number>(0);
  readonly emergencyBrake = input<boolean>(false);

  readonly distanceDisplay = computed(() => {
    const t = this.telemetry();
    return t ? t.distanceCm.toFixed(1) : '—';
  });

  readonly distanceSeverity = computed<MetricSeverity>(() => {
    const t = this.telemetry();
    if (!t) {
      return 'neutral';
    }
    if (this.emergencyBrake() || t.distanceCm <= 25) {
      return 'alert';
    }
    if (t.distanceCm <= 45) {
      return 'warning';
    }
    return 'ok';
  });

  readonly distanceProgress = computed<number | null>(() => {
    const t = this.telemetry();
    if (!t) {
      return null;
    }
    return Math.min(100, Math.max(0, (t.distanceCm / 150) * 100));
  });

  readonly tiltDisplay = computed(() => {
    const t = this.telemetry();
    return t ? t.estimatedTiltDeg.toFixed(1) : '—';
  });

  readonly tiltSeverity = computed<MetricSeverity>(() => {
    if (!this.telemetry()) {
      return 'neutral';
    }
    const absTilt = this.absTiltDeg();
    if (absTilt >= this.config().alertThresholdDeg) {
      return 'alert';
    }
    if (absTilt >= this.config().warningThresholdDeg) {
      return 'warning';
    }
    return 'ok';
  });

  readonly tiltProgress = computed<number | null>(() => {
    if (!this.telemetry()) {
      return null;
    }
    const maxScale = Math.max(45, this.config().alertThresholdDeg * 1.25);
    return Math.min(100, (this.absTiltDeg() / maxScale) * 100);
  });

  readonly tiltMaxScale = computed(() =>
    Math.max(45, Math.ceil(this.config().alertThresholdDeg * 1.5)),
  );

  readonly tiltNeedleOffset = computed(() => {
    if (!this.telemetry()) {
      return 0;
    }
    const maxScale = this.tiltMaxScale();
    return Math.min(100, Math.max(0, (this.absTiltDeg() / maxScale) * 100));
  });

  readonly warningMarkerOffset = computed(() => {
    const maxScale = this.tiltMaxScale();
    return Math.min(100, Math.max(0, (this.config().warningThresholdDeg / maxScale) * 100));
  });

  readonly alertMarkerOffset = computed(() => {
    const maxScale = this.tiltMaxScale();
    return Math.min(100, Math.max(0, (this.config().alertThresholdDeg / maxScale) * 100));
  });

  readonly brakeDisplay = computed(() => {
    if (!this.telemetry()) {
      return 'SIN DATOS';
    }
    return this.emergencyBrake() ? 'ACTIVADO' : 'INACTIVO';
  });

  readonly brakeSeverity = computed<MetricSeverity>(() => {
    if (!this.telemetry()) {
      return 'neutral';
    }
    return this.emergencyBrake() ? 'alert' : 'ok';
  });

  readonly brakeSubtitle = computed(() => {
    if (!this.telemetry()) {
      return 'Esperando telemetría del ESP32';
    }
    return this.emergencyBrake()
      ? "Avance ('F') bloqueado — permite B / L / R"
      : 'Tracción habilitada sin bloqueo';
  });

  readonly gyroPeakDisplay = computed(() =>
    this.telemetry() ? this.peakGyroDps().toFixed(1) : '—',
  );

  readonly gyroSeverity = computed<MetricSeverity>(() => {
    if (!this.telemetry()) {
      return 'neutral';
    }
    const peak = this.peakGyroDps();
    const limit = this.config().gyroSpikeThreshold;
    if (peak >= limit) {
      return 'alert';
    }
    if (peak >= limit * 0.75) {
      return 'warning';
    }
    return 'ok';
  });

  readonly gyroProgress = computed<number | null>(() => {
    if (!this.telemetry()) {
      return null;
    }
    const limit = Math.max(1, this.config().gyroSpikeThreshold);
    return Math.min(100, (this.peakGyroDps() / limit) * 100);
  });
}
