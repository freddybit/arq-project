import { ChangeDetectionStrategy, Component, computed, input } from '@angular/core';
import { SystemStatus, ThresholdConfig } from '../../core/models/monitor.model';

@Component({
  selector: 'app-traffic-light-panel',
  standalone: true,
  templateUrl: './traffic-light-panel.html',
  styleUrl: './traffic-light-panel.css',
  changeDetection: ChangeDetectionStrategy.OnPush,
})
export class TrafficLightPanelComponent {
  readonly status = input.required<SystemStatus>();
  readonly config = input.required<ThresholdConfig>();
  readonly emergencyBrake = input<boolean>(false);

  readonly statusTitle = computed(() => {
    switch (this.status()) {
      case 'OK':
        return 'OK · SEGURO';
      case 'WARNING':
        return 'WARNING · PRECAUCIÓN';
      case 'ALERT':
        return this.emergencyBrake() ? 'ALERT · FRENO ACTIVO' : 'ALERT · CRÍTICO';
    }
  });

  readonly statusDescription = computed(() => {
    switch (this.status()) {
      case 'OK':
        return 'Parámetros nominales en inclinación y distancia.';
      case 'WARNING':
        return 'Inclinación preventiva detectada sobre el umbral de aviso.';
      case 'ALERT':
        return 'Condición crítica: volcamiento potencial, pico angular o freno autónomo.';
    }
  });
}
