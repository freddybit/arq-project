export const BLE_DEVICE_NAME = 'Wheelchair-ESP32';
export const BLE_SERVICE_UUID = '4fafc201-1fb5-459e-8fcc-c5c9c331914b';
export const BLE_CONTROL_CHAR_UUID = 'beb5483e-36e1-4688-b7f5-ea07361b26a8';

export const BLE_COMMANDS = {
  FORWARD: 'F',
  BACKWARD: 'B',
  LEFT: 'L',
  RIGHT: 'R',
  STOP: 'S',
} as const;

export const CONFIG_ENDPOINT = '/config';
