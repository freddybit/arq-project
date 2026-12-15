import { Injectable, OnDestroy, computed, signal } from '@angular/core';
import {
  BLE_COMMANDS,
  BLE_CONTROL_CHAR_UUID,
  BLE_DEVICE_NAME,
  BLE_SERVICE_UUID,
} from '../constants/contracts.constants';
import {
  BleCommand,
  BleConnectionStatus,
  BleErrorCode,
  BleErrorState,
} from '../models/ble-control.model';

@Injectable({
  providedIn: 'root',
})
export class BleControlService implements OnDestroy {
  private readonly textEncoder = new TextEncoder();

  private device: BluetoothDevice | null = null;
  private controlCharacteristic: BluetoothRemoteGATTCharacteristic | null = null;
  private intentionalDisconnect = false;
  private writeInFlight = false;
  private commandQueue: BleCommand[] = [];

  private readonly supportedSignal = signal<boolean>(this.detectBluetoothSupport());
  private readonly connectionStatusSignal = signal<BleConnectionStatus>(
    this.detectBluetoothSupport() ? 'disconnected' : 'unsupported',
  );
  private readonly deviceNameSignal = signal<string | null>(null);
  private readonly activeCommandSignal = signal<BleCommand>(BLE_COMMANDS.STOP);
  private readonly lastErrorSignal = signal<BleErrorState | null>(null);
  private readonly lastCommandAtSignal = signal<number | null>(null);

  readonly isSupported = this.supportedSignal.asReadonly();
  readonly connectionStatus = this.connectionStatusSignal.asReadonly();
  readonly deviceName = this.deviceNameSignal.asReadonly();
  readonly activeCommand = this.activeCommandSignal.asReadonly();
  readonly lastError = this.lastErrorSignal.asReadonly();
  readonly lastCommandAt = this.lastCommandAtSignal.asReadonly();

  readonly isConnected = computed(() => this.connectionStatusSignal() === 'connected');
  readonly isConnecting = computed(() => this.connectionStatusSignal() === 'connecting');
  readonly canSendCommands = computed(
    () => this.connectionStatusSignal() === 'connected' && this.controlCharacteristic !== null,
  );

  private readonly onGattServerDisconnected = (): void => {
    this.handleUnexpectedDisconnect();
  };

  ngOnDestroy(): void {
    void this.disconnect();
  }

  async connect(): Promise<boolean> {
    if (!this.detectBluetoothSupport() || !navigator.bluetooth) {
      this.supportedSignal.set(false);
      this.connectionStatusSignal.set('unsupported');
      this.setError(
        'UNSUPPORTED',
        'Este navegador no soporta Web Bluetooth API. Usa Chrome, Edge u Opera en escritorio o Android sobre HTTPS/localhost.',
      );
      return false;
    }

    if (this.connectionStatusSignal() === 'connecting') {
      return false;
    }

    this.intentionalDisconnect = false;
    this.lastErrorSignal.set(null);
    this.connectionStatusSignal.set('connecting');

    try {
      const selectedDevice = await navigator.bluetooth.requestDevice({
        filters: [{ name: BLE_DEVICE_NAME }, { services: [BLE_SERVICE_UUID] }],
        optionalServices: [BLE_SERVICE_UUID],
      });

      this.detachDeviceListener();
      this.device = selectedDevice;
      this.device.addEventListener('gattserverdisconnected', this.onGattServerDisconnected);

      if (!selectedDevice.gatt) {
        throw new Error('El dispositivo seleccionado no expone servidor GATT.');
      }

      const gattServer = await selectedDevice.gatt.connect();
      const service = await gattServer.getPrimaryService(BLE_SERVICE_UUID);
      const characteristic = await service.getCharacteristic(BLE_CONTROL_CHAR_UUID);

      this.controlCharacteristic = characteristic;
      this.commandQueue = [];
      this.writeInFlight = false;
      this.deviceNameSignal.set(selectedDevice.name ?? BLE_DEVICE_NAME);
      this.connectionStatusSignal.set('connected');
      this.activeCommandSignal.set(BLE_COMMANDS.STOP);

      await this.sendStop();
      return true;
    } catch (error: unknown) {
      this.cleanupConnectionRefs();
      this.activeCommandSignal.set(BLE_COMMANDS.STOP);
      const mapped = this.mapConnectError(error);
      this.connectionStatusSignal.set(mapped.code === 'CANCELLED' ? 'disconnected' : 'error');
      this.setError(mapped.code, mapped.message);
      return false;
    }
  }

  async disconnect(): Promise<void> {
    this.intentionalDisconnect = true;
    this.commandQueue = [];

    if (this.controlCharacteristic && this.device?.gatt?.connected) {
      try {
        await this.writeCommandBytes(this.controlCharacteristic, BLE_COMMANDS.STOP);
      } catch {
        // Ignorado durante cierre intencional de sesión GATT.
      }
    }

    const activeDevice = this.device;
    this.cleanupConnectionRefs();

    if (activeDevice?.gatt?.connected) {
      activeDevice.gatt.disconnect();
    }

    this.deviceNameSignal.set(null);
    this.activeCommandSignal.set(BLE_COMMANDS.STOP);
    this.connectionStatusSignal.set(this.supportedSignal() ? 'disconnected' : 'unsupported');
    this.lastErrorSignal.set(null);
  }

  sendCommand(command: BleCommand): Promise<boolean> {
    if (!this.canSendCommands()) {
      if (command === BLE_COMMANDS.STOP) {
        this.activeCommandSignal.set(BLE_COMMANDS.STOP);
      }
      return Promise.resolve(false);
    }

    this.activeCommandSignal.set(command);
    this.enqueueCommand(command);
    return this.flushQueue();
  }

  sendStop(): Promise<boolean> {
    return this.sendCommand(BLE_COMMANDS.STOP);
  }

  clearError(): void {
    this.lastErrorSignal.set(null);
    if (this.connectionStatusSignal() === 'error') {
      this.connectionStatusSignal.set(this.supportedSignal() ? 'disconnected' : 'unsupported');
    }
  }

  private enqueueCommand(command: BleCommand): void {
    if (command === BLE_COMMANDS.STOP) {
      // Prioridad absoluta al frenado: descarta comandos direccionales pendientes.
      this.commandQueue = [BLE_COMMANDS.STOP];
      return;
    }

    if (this.commandQueue.length === 0) {
      this.commandQueue.push(command);
      return;
    }

    const lastQueued = this.commandQueue[this.commandQueue.length - 1];
    if (lastQueued === BLE_COMMANDS.STOP) {
      this.commandQueue.push(command);
      return;
    }

    this.commandQueue[this.commandQueue.length - 1] = command;
  }

  private async flushQueue(): Promise<boolean> {
    if (this.writeInFlight) {
      return true;
    }

    this.writeInFlight = true;
    let allSucceeded = true;

    try {
      while (this.commandQueue.length > 0) {
        const nextCommand = this.commandQueue.shift();
        const characteristic = this.controlCharacteristic;

        if (!nextCommand || !characteristic || !this.device?.gatt?.connected) {
          this.commandQueue = [];
          this.activeCommandSignal.set(BLE_COMMANDS.STOP);
          return false;
        }

        try {
          await this.writeCommandBytes(characteristic, nextCommand);
          this.lastCommandAtSignal.set(Date.now());
        } catch (error: unknown) {
          allSucceeded = false;
          this.commandQueue = [];
          this.activeCommandSignal.set(BLE_COMMANDS.STOP);
          const message =
            error instanceof Error
              ? error.message
              : 'Error desconocido al escribir comando en la característica BLE.';
          this.setError('WRITE_FAILED', `No se pudo enviar '${nextCommand}' por BLE: ${message}`);
          break;
        }
      }
    } finally {
      this.writeInFlight = false;
    }

    return allSucceeded;
  }

  private async writeCommandBytes(
    characteristic: BluetoothRemoteGATTCharacteristic,
    command: BleCommand,
  ): Promise<void> {
    const payload = this.textEncoder.encode(command);

    if (characteristic.properties.writeWithoutResponse) {
      await characteristic.writeValueWithoutResponse(payload);
      return;
    }

    if (characteristic.properties.write) {
      await characteristic.writeValueWithResponse(payload);
      return;
    }

    await characteristic.writeValue(payload);
  }

  private handleUnexpectedDisconnect(): void {
    if (this.intentionalDisconnect) {
      return;
    }

    this.cleanupConnectionRefs();
    this.deviceNameSignal.set(null);
    this.activeCommandSignal.set(BLE_COMMANDS.STOP);
    this.connectionStatusSignal.set('disconnected');
    this.setError(
      'DISCONNECTED',
      `Se perdió la conexión BLE con ${BLE_DEVICE_NAME}. Reconecta antes de volver a conducir.`,
    );
  }

  private cleanupConnectionRefs(): void {
    this.detachDeviceListener();
    this.controlCharacteristic = null;
    this.device = null;
    this.commandQueue = [];
    this.writeInFlight = false;
  }

  private detachDeviceListener(): void {
    if (this.device) {
      this.device.removeEventListener('gattserverdisconnected', this.onGattServerDisconnected);
    }
  }

  private detectBluetoothSupport(): boolean {
    return typeof navigator !== 'undefined' && 'bluetooth' in navigator && Boolean(navigator.bluetooth);
  }

  private setError(code: BleErrorCode, message: string): void {
    this.lastErrorSignal.set({
      code,
      message,
      timestamp: Date.now(),
    });
  }

  private mapConnectError(error: unknown): { code: BleErrorCode; message: string } {
    if (error instanceof DOMException) {
      switch (error.name) {
        case 'NotFoundError':
          return {
            code: 'CANCELLED',
            message: `Selección cancelada o no se encontró "${BLE_DEVICE_NAME}" encendido dentro del alcance.`,
          };
        case 'SecurityError':
        case 'NotAllowedError':
          return {
            code: 'PERMISSION_DENIED',
            message: 'Permiso de Bluetooth denegado por el navegador o contexto no seguro (requiere HTTPS/localhost).',
          };
        case 'NetworkError':
        case 'InvalidStateError':
          return {
            code: 'CONNECTION_FAILED',
            message: `No fue posible enlazar el servicio GATT de ${BLE_DEVICE_NAME}. Verifica energía y proximidad.`,
          };
        default:
          return {
            code: 'UNKNOWN',
            message: error.message || 'Error inesperado de Web Bluetooth.',
          };
      }
    }

    if (error instanceof Error) {
      return {
        code: 'CONNECTION_FAILED',
        message: error.message,
      };
    }

    return {
      code: 'UNKNOWN',
      message: 'Error desconocido al conectar con el dispositivo BLE.',
    };
  }
}
