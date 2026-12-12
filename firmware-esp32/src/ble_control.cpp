#include "ble_control.h"
#include "config.h"
#include <Arduino.h>
#include <NimBLEDevice.h>

namespace {

portMUX_TYPE s_bleMux = portMUX_INITIALIZER_UNLOCKED;
volatile char s_latestCommand = 'S';
volatile bool s_bleConnected = false;

bool isValidCommand(char c) {
  return (c == 'F' || c == 'B' || c == 'L' || c == 'R' || c == 'S');
}

class WheelchairServerCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer* pServer) override {
    (void)pServer;
    portENTER_CRITICAL(&s_bleMux);
    s_bleConnected = true;
    s_latestCommand = 'S';
    portEXIT_CRITICAL(&s_bleMux);
  }

  void onDisconnect(NimBLEServer* pServer) override {
    (void)pServer;
    portENTER_CRITICAL(&s_bleMux);
    s_bleConnected = false;
    s_latestCommand = 'S';
    portEXIT_CRITICAL(&s_bleMux);
    NimBLEDevice::startAdvertising();
  }
};

class WheelchairControlCallbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* pCharacteristic) override {
    const std::string value = pCharacteristic->getValue();
    if (value.empty()) {
      return;
    }

    const char cmd = value[0];
    if (!isValidCommand(cmd)) {
      return;
    }

    portENTER_CRITICAL(&s_bleMux);
    s_latestCommand = cmd;
    portEXIT_CRITICAL(&s_bleMux);
  }
};

WheelchairServerCallbacks s_serverCallbacks;
WheelchairControlCallbacks s_controlCallbacks;

}  // namespace

void bleControlInit() {
  NimBLEDevice::init(Config::BLE_DEVICE_NAME);
  NimBLEDevice::setPower(ESP_PWR_LVL_P3);

  NimBLEServer* pServer = NimBLEDevice::createServer();
  pServer->setCallbacks(&s_serverCallbacks);
  pServer->advertiseOnDisconnect(true);

  NimBLEService* pService = pServer->createService(Config::BLE_SERVICE_UUID);
  NimBLECharacteristic* pControlChar = pService->createCharacteristic(
      Config::BLE_CONTROL_CHAR_UUID,
      NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
  pControlChar->setCallbacks(&s_controlCallbacks);

  pService->start();

  NimBLEAdvertising* pAdvertising = NimBLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(Config::BLE_SERVICE_UUID);
  pAdvertising->setScanResponse(true);
  pAdvertising->start();

  Serial.printf("[BLE] Servidor GATT activo: %s\n", Config::BLE_DEVICE_NAME);
}

char bleControlGetCommand() {
  portENTER_CRITICAL(&s_bleMux);
  const char cmd = s_latestCommand;
  portEXIT_CRITICAL(&s_bleMux);
  return cmd;
}

bool bleControlIsConnected() {
  portENTER_CRITICAL(&s_bleMux);
  const bool connected = s_bleConnected;
  portEXIT_CRITICAL(&s_bleMux);
  return connected;
}
