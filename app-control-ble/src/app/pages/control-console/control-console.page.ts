import { Component } from '@angular/core';
import { BleConnectionBarComponent } from '../../features/ble-connection/organisms/ble-connection-bar/ble-connection-bar.component';
import { ThresholdConfigPanelComponent } from '../../features/threshold-config/organisms/threshold-config-panel/threshold-config-panel.component';
import { DrivePadComponent } from '../../features/wheelchair-drive/organisms/drive-pad/drive-pad.component';

@Component({
  selector: 'app-control-console-page',
  standalone: true,
  imports: [
    BleConnectionBarComponent,
    DrivePadComponent,
    ThresholdConfigPanelComponent,
  ],
  templateUrl: './control-console.page.html',
  styleUrl: './control-console.page.css',
})
export class ControlConsolePage {}
