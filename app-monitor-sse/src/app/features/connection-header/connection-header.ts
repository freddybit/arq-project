import { ChangeDetectionStrategy, Component, computed, input, output } from '@angular/core';
import { SseConnectionState } from '../../core/models/monitor.model';
import { formatTimeIso } from '../../core/utils/formatters';
import { ActionButtonComponent } from '../../shared/ui/atoms/action-button/action-button';
import {
  StatusPillComponent,
  StatusPillVariant,
} from '../../shared/ui/atoms/status-pill/status-pill';

@Component({
  selector: 'app-connection-header',
  standalone: true,
  imports: [StatusPillComponent, ActionButtonComponent],
  templateUrl: './connection-header.html',
  styleUrl: './connection-header.css',
  changeDetection: ChangeDetectionStrategy.OnPush,
})
export class ConnectionHeaderComponent {
  readonly connectionState = input.required<SseConnectionState>();
  readonly reconnectAttempt = input<number>(0);
  readonly lastReceivedAt = input<string | null>(null);
  readonly lastError = input<string | null>(null);
  readonly isLoadingState = input<boolean>(false);

  readonly reconnectRequested = output<void>();
  readonly syncRequested = output<void>();

  readonly statusPillLabel = computed(() => {
    switch (this.connectionState()) {
      case 'CONNECTED':
        return 'Conectado SSE';
      case 'CONNECTING':
        return 'Conectando SSE...';
      case 'RECONNECTING':
        return `Reconectando (intento ${this.reconnectAttempt()})...`;
      case 'ERROR':
        return 'Error SSE';
      case 'DISCONNECTED':
        return 'Desconectado';
    }
  });

  readonly statusPillVariant = computed<StatusPillVariant>(() => {
    switch (this.connectionState()) {
      case 'CONNECTED':
        return 'ok';
      case 'CONNECTING':
        return 'info';
      case 'RECONNECTING':
        return 'warning';
      case 'ERROR':
        return 'alert';
      case 'DISCONNECTED':
        return 'neutral';
    }
  });

  readonly shouldPulse = computed(
    () =>
      this.connectionState() === 'CONNECTED' ||
      this.connectionState() === 'CONNECTING' ||
      this.connectionState() === 'RECONNECTING',
  );

  readonly lastSyncText = computed(() => formatTimeIso(this.lastReceivedAt()));
}
