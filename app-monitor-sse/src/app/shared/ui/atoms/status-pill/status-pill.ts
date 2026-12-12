import { ChangeDetectionStrategy, Component, input } from '@angular/core';

export type StatusPillVariant = 'ok' | 'warning' | 'alert' | 'info' | 'neutral';

@Component({
  selector: 'app-status-pill',
  standalone: true,
  templateUrl: './status-pill.html',
  styleUrl: './status-pill.css',
  changeDetection: ChangeDetectionStrategy.OnPush,
})
export class StatusPillComponent {
  readonly label = input.required<string>();
  readonly variant = input<StatusPillVariant>('neutral');
  readonly pulse = input<boolean>(false);
}
