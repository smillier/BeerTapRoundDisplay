#include <Arduino.h>
#include "scale.h"
#include "weightmeasure.h"
#include "config.h"
#include "HX711.h"

static HX711 scale;

// Only loop() talks to the HX711 (it is bit-banged, so two tasks clocking it at
// once would corrupt readings). The web server and Bluetooth tasks use these.
static volatile float lastCounts = 0; // raw HX711 counts above the zero
static volatile float scaleFactor = SCALE_CALIBRATION_FACTOR; // counts per kg
static volatile unsigned long lastReading = 0; // 0 = no reading yet
static volatile bool tareRequested = false;
static volatile bool switchRequested = false;

void scale_setup()
{
  scale.begin(HX711_DOUT_PIN, HX711_SCK_PIN);
  scaleFactor = getScaleFactor();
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
  bool tare = tareRequested;
  if (tare)
  {
    scale.tare();
    setScaleOffset(scale.get_offset());
  }
  lastCounts = scale.get_value(5);
  lastReading = millis();
  if (tare)
    tareRequested = false; // only now does lastCounts use the new zero
}

float scale_weight()
{
  return lastCounts / scaleFactor;
}

bool scale_connected()
{
  return lastReading != 0;
}

unsigned long scale_last_reading()
{
  return lastReading;
}

static bool scaleReady()
{
  unsigned long last = lastReading; // before millis(), see isWeightStale()
  return last != 0 && millis() - last <= WEIGHT_STALE_MS;
}

const char *scale_tare()
{
  if (!scaleReady())
    return "The scale is not answering";
  tareRequested = true;
  return nullptr;
}

const char *scale_set_known_weight(float knownKg)
{
  if (!scaleReady())
    return "The scale is not answering";
  if (tareRequested)
    return "Still zeroing, try again in a few seconds";
  if (!(knownKg > 0))
    return "Enter the weight in kg";
  float factor = calibrationFactor(lastCounts, knownKg);
  if (factor == 0)
    return "No added weight detected. Zero the scale, then add the weight";
  setScaleFactor(factor);
  scaleFactor = factor;
  return nullptr;
}

const char *scale_switch_mode()
{
  switchRequested = true;
  return nullptr;
}

bool scale_mode_switch_requested()
{
  return switchRequested;
}
