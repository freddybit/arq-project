import { ChangeDetectionStrategy, Component, computed, input, signal } from '@angular/core';
import { AlertRecord, IncidentFilter } from '../../core/models/monitor.model';
import { IncidentRowComponent } from '../../shared/ui/molecules/incident-row/incident-row';

@Component({
  selector: 'app-incident-log-panel',
  standalone: true,
  imports: [IncidentRowComponent],
  templateUrl: './incident-log-panel.html',
  styleUrl: './incident-log-panel.css',
  changeDetection: ChangeDetectionStrategy.OnPush,
})
export class IncidentLogPanelComponent {
  readonly alerts = input.required<AlertRecord[]>();
  readonly warningCount = input<number>(0);
  readonly criticalAlertCount = input<number>(0);
  readonly maxAlerts = input<number>(50);

  readonly activeFilter = signal<IncidentFilter>('ALL');

  readonly filteredAlerts = computed(() => {
    const filter = this.activeFilter();
    const list = this.alerts();
    if (filter === 'ALL') {
      return list;
    }
    return list.filter((item) => item.severity === filter);
  });

  setFilter(filter: IncidentFilter): void {
    this.activeFilter.set(filter);
  }
}
