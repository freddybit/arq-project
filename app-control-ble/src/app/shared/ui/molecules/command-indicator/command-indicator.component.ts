import { Component, computed, input } from '@angular/core';
import { BLE_COMMANDS } from '../../../../core/constants/contracts.constants';
import {
  BLE_COMMAND_LABELS,
  BleCommand,
} from '../../../../core/models/ble-control.model';

@Component({
  selector: 'app-command-indicator',
  standalone: true,
  templateUrl: './command-indicator.component.html',
  styleUrl: './command-indicator.component.css',
})
export class CommandIndicatorComponent {
  readonly command = input.required<BleCommand>();
  readonly connected = input<boolean>(false);
  readonly lastSentAt = input<number | null>(null);

  readonly label = computed(() => BLE_COMMAND_LABELS[this.command()]);
  readonly isStop = computed(() => this.command() === BLE_COMMANDS.STOP);
  readonly formattedTime = computed(() => {
    const ts = this.lastSentAt();
    if (!ts) {
      return 'Sin envíos';
    }
    return new Date(ts).toLocaleTimeString('es-CO', {
      hour12: false,
      hour: '2-digit',
      minute: '2-digit',
      second: '2-digit',
    });
  });
}
