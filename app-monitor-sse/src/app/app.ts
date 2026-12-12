import { ChangeDetectionStrategy, Component } from '@angular/core';
import { MonitorDashboardPage } from './pages/monitor-dashboard/monitor-dashboard';

@Component({
  selector: 'app-root',
  standalone: true,
  imports: [MonitorDashboardPage],
  templateUrl: './app.html',
  styleUrl: './app.css',
  changeDetection: ChangeDetectionStrategy.OnPush,
})
export class App {}
