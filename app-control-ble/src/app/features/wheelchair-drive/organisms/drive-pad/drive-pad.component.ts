import { Component, DestroyRef, computed, inject, signal } from '@angular/core';
import { BLE_COMMANDS } from '../../../../core/constants/contracts.constants';
import {
  BleCommand,
  DirectionalCommand,
} from '../../../../core/models/ble-control.model';
import { BleControlService } from '../../../../core/services/ble-control.service';
import { AlertBannerComponent } from '../../../../shared/ui/molecules/alert-banner/alert-banner.component';
import { CommandIndicatorComponent } from '../../../../shared/ui/molecules/command-indicator/command-indicator.component';

type InputSource = 'none' | 'pointer' | 'keyboard';

const KEY_TO_COMMAND_MAP: Record<string, BleCommand> = {
  ArrowUp: BLE_COMMANDS.FORWARD,
  KeyW: BLE_COMMANDS.FORWARD,
  ArrowDown: BLE_COMMANDS.BACKWARD,
  KeyS: BLE_COMMANDS.BACKWARD,
  ArrowLeft: BLE_COMMANDS.LEFT,
  KeyA: BLE_COMMANDS.LEFT,
  ArrowRight: BLE_COMMANDS.RIGHT,
  KeyD: BLE_COMMANDS.RIGHT,
  Space: BLE_COMMANDS.STOP,
  Escape: BLE_COMMANDS.STOP,
};

@Component({
  selector: 'app-drive-pad',
  standalone: true,
  imports: [CommandIndicatorComponent, AlertBannerComponent],
  templateUrl: './drive-pad.component.html',
  styleUrl: './drive-pad.component.css',
  host: {
    '(window:keydown)': 'onWindowKeyDown($event)',
    '(window:keyup)': 'onWindowKeyUp($event)',
    '(window:pointerup)': 'onWindowPointerEnd($event)',
    '(window:pointercancel)': 'onWindowPointerEnd($event)',
    '(window:blur)': 'onWindowBlur()',
    '(document:visibilitychange)': 'onVisibilityChange()',
  },
})
export class DrivePadComponent {
  readonly bleService = inject(BleControlService);
  private readonly destroyRef = inject(DestroyRef);

  readonly commands = BLE_COMMANDS;

  private activePointerId: number | null = null;
  private activePointerElement: HTMLElement | null = null;
  private activeKeyCode: string | null = null;

  readonly pressedCommand = signal<DirectionalCommand | null>(null);
  readonly activeInputSource = signal<InputSource>('none');
  readonly safetyNotice = signal<string | null>(null);

  readonly isMoving = computed(() => this.pressedCommand() !== null);

  constructor() {
    this.destroyRef.onDestroy(() => {
      if (this.pressedCommand() !== null || this.bleService.canSendCommands()) {
        this.resetLocalInputs();
        void this.bleService.sendStop();
      }
    });
  }

  onDirectionPointerDown(command: DirectionalCommand, event: PointerEvent): void {
    if (!this.bleService.canSendCommands()) {
      return;
    }

    if (event.pointerType === 'mouse' && event.button !== 0) {
      return;
    }

    event.preventDefault();
    this.safetyNotice.set(null);

    const target = event.currentTarget as HTMLElement | null;
    this.activePointerId = event.pointerId;
    this.activePointerElement = target;
    this.activeKeyCode = null;

    try {
      target?.setPointerCapture?.(event.pointerId);
    } catch {
      // Algunos navegadores/dispositivos no requieren captura explícita de puntero.
    }

    this.pressedCommand.set(command);
    this.activeInputSource.set('pointer');
    void this.bleService.sendCommand(command);
  }

  onDirectionPointerRelease(event: PointerEvent): void {
    if (this.activeInputSource() !== 'pointer') {
      return;
    }

    if (this.activePointerId !== null && event.pointerId !== this.activePointerId) {
      return;
    }

    this.releasePointerCaptureSafely(event.pointerId);
    this.triggerSafetyStop();
  }

  onDirectionPointerLeave(event: PointerEvent): void {
    if (this.activeInputSource() !== 'pointer') {
      return;
    }

    if (this.activePointerId !== null && event.pointerId !== this.activePointerId) {
      return;
    }

    // Seguridad hombre muerto: si el puntero abandona el botón direccional, frenar de inmediato.
    this.releasePointerCaptureSafely(event.pointerId);
    this.triggerSafetyStop();
  }

  onLostPointerCapture(): void {
    if (this.activeInputSource() === 'pointer') {
      this.triggerSafetyStop();
    }
  }

  onWindowPointerEnd(event: PointerEvent): void {
    if (this.activeInputSource() !== 'pointer') {
      return;
    }

    if (this.activePointerId !== null && event.pointerId !== this.activePointerId) {
      return;
    }

    this.releasePointerCaptureSafely(event.pointerId);
    this.triggerSafetyStop();
  }

  onManualStopPointerDown(event: PointerEvent): void {
    event.preventDefault();
    this.safetyNotice.set(null);
    this.triggerSafetyStop();
  }

  onManualStopClick(): void {
    this.safetyNotice.set(null);
    this.triggerSafetyStop();
  }

  onWindowKeyDown(event: KeyboardEvent): void {
    if (this.isEditableTarget(event.target)) {
      return;
    }

    const mapped = KEY_TO_COMMAND_MAP[event.code];
    if (!mapped) {
      return;
    }

    if (mapped === BLE_COMMANDS.STOP) {
      event.preventDefault();
      this.safetyNotice.set(null);
      this.triggerSafetyStop();
      return;
    }

    if (event.repeat) {
      event.preventDefault();
      return;
    }

    if (!this.bleService.canSendCommands()) {
      return;
    }

    event.preventDefault();
    this.safetyNotice.set(null);
    this.activePointerId = null;
    this.activePointerElement = null;
    this.activeKeyCode = event.code;
    this.pressedCommand.set(mapped);
    this.activeInputSource.set('keyboard');
    void this.bleService.sendCommand(mapped);
  }

  onWindowKeyUp(event: KeyboardEvent): void {
    if (this.activeInputSource() !== 'keyboard' || this.activeKeyCode !== event.code) {
      return;
    }

    event.preventDefault();
    this.triggerSafetyStop();
  }

  onWindowBlur(): void {
    this.handleFocusLoss('Frenado automático de seguridad (\'S\') activado por pérdida de foco de ventana.');
  }

  onVisibilityChange(): void {
    if (typeof document !== 'undefined' && document.hidden) {
      this.handleFocusLoss('Frenado automático de seguridad (\'S\') activado al ocultar la pestaña.');
    }
  }

  dismissSafetyNotice(): void {
    this.safetyNotice.set(null);
  }

  private handleFocusLoss(reason: string): void {
    const hadActiveDrive = this.pressedCommand() !== null;
    this.resetLocalInputs();

    if (this.bleService.canSendCommands()) {
      void this.bleService.sendStop();
      if (hadActiveDrive) {
        this.safetyNotice.set(reason);
      }
    }
  }

  private triggerSafetyStop(): void {
    this.resetLocalInputs();
    void this.bleService.sendStop();
  }

  private resetLocalInputs(): void {
    this.activePointerId = null;
    this.activePointerElement = null;
    this.activeKeyCode = null;
    this.pressedCommand.set(null);
    this.activeInputSource.set('none');
  }

  private releasePointerCaptureSafely(pointerId: number): void {
    const el = this.activePointerElement;
    if (!el) {
      return;
    }
    try {
      if (el.hasPointerCapture?.(pointerId)) {
        el.releasePointerCapture(pointerId);
      }
    } catch {
      // Ignorado si el navegador ya liberó la captura.
    }
  }

  private isEditableTarget(target: EventTarget | null): boolean {
    if (!(target instanceof HTMLElement)) {
      return false;
    }
    const tag = target.tagName;
    return (
      tag === 'INPUT' ||
      tag === 'TEXTAREA' ||
      tag === 'SELECT' ||
      target.isContentEditable
    );
  }
}
