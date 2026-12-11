import { ChangeDetectionStrategy, Component, DestroyRef, OnInit, inject } from '@angular/core';
import { TelemetryMonitorService } from '../../core/services/telemetry-monitor.service';
import { ConnectionHeaderComponent } from '../../features/connection-header/connection-header';
import { IncidentLogPanelComponent } from '../../features/incident-log-panel/incident-log-panel';
import { TelemetryMetricsGridComponent } from '../../features/telemetry-metrics-grid/telemetry-metrics-grid';
import { TrafficLightPanelComponent } from '../../features/traffic-light-panel/traffic-light-panel';
import { SeverityBannerComponent } from '../../shared/ui/molecules/severity-banner/severity-banner';

@Component({
  selector: 'app-monitor-dashboard',
  standalone: true,
  imports: [
    ConnectionHeaderComponent,
    SeverityBannerComponent,
    TrafficLightPanelComponent,
    TelemetryMetricsGridComponent,
    IncidentLogPanelComponent,
  ],
  templateUrl: './monitor-dashboard.html',
  styleUrl: './monitor-dashboard.css',
  changeDetection: ChangeDetectionStrategy.OnPush,
})
export class MonitorDashboardPage implements OnInit {
  protected readonly monitorService = inject(TelemetryMonitorService);
  private readonly destroyRef = inject(DestroyRef);

  constructor() {
    this.destroyRef.onDestroy(() => {
      this.monitorService.disconnect();
    });
  }

  ngOnInit(): void {
    this.monitorService.start();
  }
}
