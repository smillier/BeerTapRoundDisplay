#include <Arduino.h>
#include "ble_client.h"
#include "config.h"
#include "weightmeasure.h"

#include <NimBLEDevice.h>
#include <mutex>

static NimBLEClient *pClient = nullptr;
static const NimBLEAdvertisedDevice *scaleDevice = nullptr;
static NimBLERemoteCharacteristic *pWeightChar = nullptr;
static NimBLERemoteCharacteristic *pCommandChar = nullptr;

// Held while pClient is replaced or a command is running: loop() and the web
// server are different tasks.
static std::mutex clientMutex;

static volatile bool foundScale = false;
static volatile bool connected = false;
static unsigned long lastReconnectAttempt = 0;

static volatile float lastWeight = 0.0f;
static volatile unsigned long lastWeightMillis = 0;

// Empty until paired (or loaded from a previous pairing in config.h's
// Preferences storage) - see the module header comment in ble_client.h.
static String pairedMac;

// ---------------------------------------------------------------------------
// Scan callback: filters advertised devices down to our scale by service
// UUID, and - once paired - to that scale's specific BLE address, so a
// second scale/display pair nearby can't get cross-connected.
// ---------------------------------------------------------------------------
class ScaleScanCallbacks : public NimBLEScanCallbacks
{
  void onResult(const NimBLEAdvertisedDevice *advertisedDevice)
  {
    if (!advertisedDevice->isAdvertisingService(NimBLEUUID(BLE_SERVICE_UUID)))
      return;

    String mac = advertisedDevice->getAddress().toString().c_str();
    if (pairedMac.length() > 0 && !mac.equalsIgnoreCase(pairedMac))
      return; // a scale, but not ours - keep scanning

    Serial.println("Scale found, stopping scan");
    NimBLEDevice::getScan()->stop();
    scaleDevice = advertisedDevice;
    foundScale = true;
  }
};

static void weightNotifyCallback(NimBLERemoteCharacteristic *characteristic,
                                  uint8_t *data, size_t length, bool isNotify)
{
  if (length == sizeof(float))
  {
    float weight;
    memcpy(&weight, data, sizeof(float));
    lastWeight = weight;
    lastWeightMillis = millis();
  }
}

class ScaleClientCallbacks : public NimBLEClientCallbacks
{
  void onDisconnect(NimBLEClient *client, int reason)
  {
    connected = false;
    Serial.println("Scale disconnected");
  }
};

static bool connectToScale()
{
  std::lock_guard<std::mutex> lock(clientMutex);
  Serial.println("Connecting to scale...");

  // createClient() only has room for NIMBLE_MAX_CONNECTIONS (3) clients -
  // without freeing the previous one first, the 4th reconnect since boot
  // would get nullptr back and crash on the next line.
  if (pClient != nullptr)
    NimBLEDevice::deleteClient(pClient);

  pClient = NimBLEDevice::createClient();
  pClient->setClientCallbacks(new ScaleClientCallbacks(), false);

  if (!pClient->connect(scaleDevice))
  {
    Serial.println("Failed to connect to scale");
    return false;
  }

  NimBLERemoteService *pService = pClient->getService(BLE_SERVICE_UUID);
  if (pService == nullptr)
  {
    Serial.println("Scale service not found");
    pClient->disconnect();
    return false;
  }

  pWeightChar = pService->getCharacteristic(BLE_WEIGHT_UUID);
  pCommandChar = pService->getCharacteristic(BLE_COMMAND_UUID);

  if (pWeightChar == nullptr || !pWeightChar->canNotify())
  {
    Serial.println("Weight characteristic not usable");
    pClient->disconnect();
    return false;
  }
  if (pCommandChar == nullptr || !pCommandChar->canRead())
  {
    Serial.println("The scale board runs an older firmware, update it");
    pClient->disconnect();
    return false;
  }

  pWeightChar->subscribe(true, weightNotifyCallback);

  if (pairedMac.length() == 0)
  {
    pairedMac = scaleDevice->getAddress().toString().c_str();
    setPairedScaleMac(pairedMac);
    Serial.println("Paired with scale " + pairedMac);
  }

  connected = true;
  Serial.println("Connected to scale");
  return true;
}

void ble_client_init()
{
  NimBLEDevice::init("");
  pairedMac = getPairedScaleMac();

  NimBLEScan *pScan = NimBLEDevice::getScan();
  pScan->setScanCallbacks(new ScaleScanCallbacks(), false);
  pScan->setInterval(45);
  pScan->setWindow(15);
  pScan->setActiveScan(true);
  pScan->start(5, false);
}

void ble_client_loop()
{
  if (foundScale && !connected)
  {
    foundScale = false;
    if (!connectToScale())
    {
      // will retry on the next reconnect tick below
    }
  }

  if (!connected && !foundScale)
  {
    unsigned long now = millis();
    if (now - lastReconnectAttempt > BLE_RECONNECT_PERIOD_MS)
    {
      lastReconnectAttempt = now;
      Serial.println("Scanning for scale...");
      NimBLEDevice::getScan()->start(5, false);
    }
  }
}

// Sends a command to the scale and gives back its answer: null when it worked.
static const char *sendCommand(const uint8_t *command, size_t length)
{
  static char answer[80];
  std::unique_lock<std::mutex> lock(clientMutex, std::try_to_lock);
  if (!lock || !connected)
    return "The scale is not connected";

  bool sent = pCommandChar->writeValue(command, length, true);
  if (sent)
    strlcpy(answer, pCommandChar->readValue().c_str(), sizeof(answer));
  if (!sent || !connected)
    return "The scale did not answer";
  return answer[0] ? answer : nullptr;
}

const char *scale_tare()
{
  const uint8_t command = BLE_CMD_TARE;
  return sendCommand(&command, 1);
}

const char *scale_set_known_weight(float knownKg)
{
  uint8_t command[1 + sizeof(knownKg)] = {BLE_CMD_CALIBRATE};
  memcpy(command + 1, &knownKg, sizeof(knownKg));
  return sendCommand(command, sizeof(command));
}

const char *scale_switch_mode()
{
  const uint8_t command = BLE_CMD_SWITCH_MODE;
  return sendCommand(&command, 1);
}

float scale_weight()
{
  return lastWeight;
}

bool scale_connected()
{
  return connected;
}

unsigned long scale_last_reading()
{
  return lastWeightMillis;
}

void ble_client_reset_pairing()
{
  pairedMac = "";
  setPairedScaleMac("");
  if (connected && pClient != nullptr)
    pClient->disconnect(); // onDisconnect() clears `connected`; loop() rescans and re-pairs
}

String ble_client_get_paired_mac()
{
  return pairedMac;
}
