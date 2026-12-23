#include <Arduino.h>
#include "weightmeasure.h"
#include "config.h"

static bool demoMode = false;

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
  return scale_weight();
}

int getKegPercent()
{
  return kegPercent(getWeight(), getBeerSg(), getBeerCapacity());
}

bool isScaleConnected()
{
  return demoMode || scale_connected();
}

bool isWeightStale()
{
  // Read before millis(): another task updates it, and a newer value would wrap
  unsigned long last = scale_last_reading();
  return !demoMode && (last == 0 || millis() - last > WEIGHT_STALE_MS);
}
