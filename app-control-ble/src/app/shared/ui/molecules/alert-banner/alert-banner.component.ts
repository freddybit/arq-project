import { Component, input, output } from '@angular/core';

export type AlertBannerVariant = 'info' | 'success' | 'warning' | 'danger';

@Component({
  selector: 'app-alert-banner',
  standalone: true,
  templateUrl: './alert-banner.component.html',
  styleUrl: './alert-banner.component.css',
})
export class AlertBannerComponent {
  readonly variant = input<AlertBannerVariant>('info');
  readonly title = input<string>('');
  readonly message = input.required<string>();
  readonly dismissible = input<boolean>(false);

  readonly dismissed = output<void>();
}
