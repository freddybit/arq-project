import { Component } from '@angular/core';
import { ControlConsolePage } from './pages/control-console/control-console.page';

@Component({
  selector: 'app-root',
  standalone: true,
  imports: [ControlConsolePage],
  templateUrl: './app.html',
  styleUrl: './app.css',
})
export class App {}
