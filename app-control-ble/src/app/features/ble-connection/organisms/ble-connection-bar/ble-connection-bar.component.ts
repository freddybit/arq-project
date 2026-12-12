import { Component, computed, inject } from '@angular/core';
import {
  BLE_CONTROL_CHAR_UUID,
  BLE_DEVICE_NAME,
  BLE_SERVICE_UUID,
} from '../../../../core/constants/contracts.constants';
import { BleControlService } from '../../../../core/services/ble-control.service';
import { ActionButtonComponent } from '../../../../shared/ui/atoms/action-button/action-button.component';
import {
  BadgeVariant,
  StatusBadgeComponent,
} from '../../../../shared/ui/atoms/status-badge/status-badge.component';
import { AlertBannerComponent } from '../../../../shared/ui/molecules/alert-banner/alert-banner.component';

@Component({
  selector: 'app-ble-connection-bar',
  standalone: true,
  imports: [StatusBadgeComponent, ActionButtonComponent, AlertBannerComponent],
  templateUrl: './ble-connection-bar.component.html',
  styleUrl: './ble-connection-bar.component.css',
})
export class BleConnectionBarComponent {
  readonly bleService = inject(BleControlService);

  readonly targetDeviceName = BLE_DEVICE_NAME;
  readonly serviceUuid = BLE_SERVICE_UUID;
  readonly characteristicUuid = BLE_CONTROL_CHAR_UUID;

  readonly badgeLabel = computed(() => {
    switch (this.bleService.connectionStatus()) {
      case 'unsupported':
        return 'Web BLE no soportado';
      case 'connecting':
        return 'Conectando BLE...';
      case 'connected':
        return `Conectado: ${this.bleService.deviceName() ?? BLE_DEVICE_NAME}`;
      case 'error':
        return 'Error de enlace BLE';
      default:
        return 'BLE Desconectado';
    }
  });

  readonly badgeVariant = computed<BadgeVariant>(() => {
    switch (this.bleService.connectionStatus()) {
      case 'connected':
        return 'success';
      case 'connecting':
        return 'info';
      case 'unsupported':
      case 'error':
        return 'danger';
      default:
        return 'warning';
    }
  });

  onConnect(): void {
    void this.bleService.connect();
  }

  onDisconnect(): void {
    void this.bleService.disconnect();
  }

  onDismissError(): void {
    this.bleService.clearError();
  }
}
