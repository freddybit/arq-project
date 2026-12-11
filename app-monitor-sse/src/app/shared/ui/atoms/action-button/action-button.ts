import { ChangeDetectionStrategy, Component, input, output } from '@angular/core';

export type ActionButtonVariant = 'primary' | 'secondary' | 'danger';

@Component({
  selector: 'app-action-button',
  standalone: true,
  templateUrl: './action-button.html',
  styleUrl: './action-button.css',
  changeDetection: ChangeDetectionStrategy.OnPush,
})
export class ActionButtonComponent {
  readonly label = input.required<string>();
  readonly variant = input<ActionButtonVariant>('secondary');
  readonly disabled = input<boolean>(false);
  readonly clicked = output<void>();

  onClick(): void {
    if (!this.disabled()) {
      this.clicked.emit();
    }
  }
}
