import { ChangeDetectionStrategy, Component, computed, input } from '@angular/core';

export type MetricSeverity = 'ok' | 'warning' | 'alert' | 'neutral';

@Component({
  selector: 'app-metric-card',
  standalone: true,
  templateUrl: './metric-card.html',
  styleUrl: './metric-card.css',
  changeDetection: ChangeDetectionStrategy.OnPush,
})
export class MetricCardComponent {
  readonly title = input.required<string>();
  readonly value = input.required<string>();
  readonly unit = input<string>('');
  readonly subtitle = input<string>('');
  readonly severity = input<MetricSeverity>('neutral');
  readonly progressPercent = input<number | null>(null);

  readonly clampedProgress = computed(() => {
    const raw = this.progressPercent();
    if (raw === null || Number.isNaN(raw)) {
      return null;
    }
    return Math.max(0, Math.min(100, raw));
  });
}
