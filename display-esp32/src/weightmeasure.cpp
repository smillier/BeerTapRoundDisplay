#include <Arduino.h>
#include "weightmeasure.h"
#include "config.h"
#include "ble_client.h"

// The HX711 is no longer wired to this board: the weight now comes from the
// remote scale board (ESP32-C6 + HX711) over BLE. See ble_client.cpp.

static bool demoMode = false;

void scale_setup()
{
  ble_client_init();
}

void scale_calibrate()
{
  ble_client_send_tare();
}

void scale_reset_pairing()
{
  ble_client_reset_pairing();
}

String scale_get_paired_mac()
{
  return ble_client_get_paired_mac();
}

void setDemoMode(bool on)
{
  demoMode = on;
}

bool isDemoMode()
{
  return demoMode;
}

float getWeight()
{
  if (demoMode)
  {
    // Triangle wave 0 -> capacity -> 0 over 20s, so the gauge sweeps its
    // whole range instead of sitting at one value.
    const unsigned long periodMs = 20000;
    unsigned long phaseMs = millis() % periodMs;
    float fraction = phaseMs < periodMs / 2
                          ? (float)phaseMs / (periodMs / 2)
                          : 2.0 - (float)phaseMs / (periodMs / 2);
    return fraction * getBeerCapacity() * (getBeerSg() == 0.0 ? 1.0 : getBeerSg());
  }
  return ble_client_get_weight();
}

float getVolume()
{
  float sg = getBeerSg();
  if (sg == 0.0)
    return 0.0;
  float volume = getWeight() / sg;
  return volume;
}

bool isScaleConnected()
{
  if (demoMode)
    return true;
  return ble_client_is_connected();
}

bool isWeightStale()
{
  if (demoMode)
    return false;
  return (millis() - ble_client_last_update()) > BLE_WEIGHT_STALE_MS;
}
