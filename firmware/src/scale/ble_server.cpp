#include <Arduino.h>
#include "ble_server.h"
#include "config.h"
#include "weightmeasure.h"

#include <NimBLEDevice.h>

static NimBLECharacteristic *pWeightChar = nullptr;
static volatile bool clientConnected = false;

class ScaleServerCallbacks : public NimBLEServerCallbacks
{
  void onConnect(NimBLEServer *pServer, NimBLEConnInfo &connInfo)
  {
    clientConnected = true;
    Serial.println("Display connected");
  }

  void onDisconnect(NimBLEServer *pServer, NimBLEConnInfo &connInfo, int reason)
  {
    clientConnected = false;
    Serial.println("Display disconnected, resuming advertising");
    NimBLEDevice::startAdvertising();
  }
};

static const char *runCommand(const uint8_t *data, size_t length)
{
  if (length == 1 && data[0] == BLE_CMD_TARE)
    return scale_tare();
  if (length == 1 && data[0] == BLE_CMD_SWITCH_MODE)
    return scale_switch_mode();
  if (length == 1 + sizeof(float) && data[0] == BLE_CMD_CALIBRATE)
  {
    float knownKg;
    memcpy(&knownKg, data + 1, sizeof(knownKg));
    return scale_set_known_weight(knownKg);
  }
  return "The scale does not know this command, update its firmware";
}

class ScaleCommandCallbacks : public NimBLECharacteristicCallbacks
{
  // Runs before the write is acknowledged, so the display can read the answer
  // as soon as its write returns.
  void onWrite(NimBLECharacteristic *pChar, NimBLEConnInfo &connInfo)
  {
    NimBLEAttValue command = pChar->getValue();
    const char *error = runCommand(command.data(), command.length());
    pChar->setValue(error ? error : "");
  }
};

void ble_server_init()
{
  NimBLEDevice::init(BLE_DEVICE_NAME);

  NimBLEServer *pServer = NimBLEDevice::createServer();
  pServer->setCallbacks(new ScaleServerCallbacks());

  NimBLEService *pService = pServer->createService(BLE_SERVICE_UUID);

  pWeightChar = pService->createCharacteristic(
      BLE_WEIGHT_UUID,
      NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);

  NimBLECharacteristic *pCommandChar = pService->createCharacteristic(
      BLE_COMMAND_UUID,
      NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE);
  pCommandChar->setCallbacks(new ScaleCommandCallbacks());

  NimBLEAdvertising *pAdvertising = NimBLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(BLE_SERVICE_UUID);
  pAdvertising->enableScanResponse(true);
  pAdvertising->start();

  Serial.println("BLE server advertising as " BLE_DEVICE_NAME);
}

void ble_notify_weight()
{
  // Nothing is sent when the HX711 stops answering: the display then shows
  // the weight as stale by itself.
  if (!isScaleConnected() || isWeightStale())
    return;

  float kg = getWeight();
  pWeightChar->setValue((uint8_t *)&kg, sizeof(kg));
  if (clientConnected)
    pWeightChar->notify();
}

bool ble_server_has_client()
{
  return clientConnected;
}
