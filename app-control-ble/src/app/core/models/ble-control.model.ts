import { BLE_COMMANDS } from '../constants/contracts.constants';

export type BleCommand = (typeof BLE_COMMANDS)[keyof typeof BLE_COMMANDS];

export type DirectionalCommand = Exclude<BleCommand, 'S'>;

export type BleConnectionStatus =
  | 'unsupported'
  | 'disconnected'
  | 'connecting'
  | 'connected'
  | 'error';

export type BleErrorCode =
  | 'UNSUPPORTED'
  | 'CANCELLED'
  | 'PERMISSION_DENIED'
  | 'CONNECTION_FAILED'
  | 'DISCONNECTED'
  | 'WRITE_FAILED'
  | 'UNKNOWN';

export interface BleErrorState {
  code: BleErrorCode;
  message: string;
  timestamp: number;
}

export const BLE_COMMAND_LABELS: Record<BleCommand, string> = {
  F: 'Avanzar',
  B: 'Retroceder',
  L: 'Girar Izquierda',
  R: 'Girar Derecha',
  S: 'Frenado / Detenido',
};
