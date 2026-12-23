#include <Arduino.h>
#include "weightmeasure.h"
#include "config.h"
#include "HX711.h"

static HX711 scale;
static bool demoMode = false;

// Only loop() talks to the HX711 (it is bit-banged, so two tasks clocking it at
// once would corrupt readings). The web server task uses these instead.
static volatile float lastWeight = 0;
static volatile unsigned long lastReading = 0; // 0 = no reading yet
static volatile bool tareRequested = false;

void scale_setup()
{
  scale.begin(HX711_DOUT_PIN, HX711_SCK_PIN);
  scale.set_scale(SCALE_CALIBRATION_FACTOR);
  // Reuse the saved zero: taring on every boot would zero out a keg that is
  // already on the scale after a power cut or an OTA update.
  if (hasScaleOffset())
    scale.set_offset(getScaleOffset());
  else
    tareRequested = true;
}

void scale_loop()
{
  // The HX711 calls below wait forever if it never signals ready.
  if (!scale.wait_ready_timeout(1000))
  {
    Serial.println("HX711 not responding");
    // Drop a pending tare: done later, it could zero out a full keg
    tareRequested = !hasScaleOffset();
    return;
  }
  if (tareRequested)
  {
    tareRequested = false;
    scale.tare();
    setScaleOffset(scale.get_offset());
  }
  lastWeight = scale.get_units(5);
  lastReading = millis();
}

bool scale_calibrate()
{
  if (lastReading == 0 || millis() - lastReading > WEIGHT_STALE_MS)
    return false;
  tareRequested = true;
  return true;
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
  return lastWeight;
}

int getKegPercent()
{
  return kegPercent(getWeight(), getBeerSg(), getBeerCapacity());
}

bool isScaleConnected()
{
  return demoMode || lastReading != 0;
}

bool isWeightStale()
{
  return !demoMode && millis() - lastReading > WEIGHT_STALE_MS;
}
