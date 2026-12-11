import { Component, input, output } from '@angular/core';

export type ActionButtonVariant = 'primary' | 'secondary' | 'danger' | 'ghost';

@Component({
  selector: 'app-action-button',
  standalone: true,
  templateUrl: './action-button.component.html',
  styleUrl: './action-button.component.css',
})
export class ActionButtonComponent {
  readonly label = input.required<string>();
  readonly variant = input<ActionButtonVariant>('primary');
  readonly type = input<'button' | 'submit'>('button');
  readonly disabled = input<boolean>(false);
  readonly busy = input<boolean>(false);

  readonly pressed = output<void>();

  handleClick(): void {
    if (!this.disabled() && !this.busy()) {
      this.pressed.emit();
    }
  }
}
