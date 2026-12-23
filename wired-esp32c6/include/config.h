#ifndef __CONFIG_H__
#define __CONFIG_H__

#include <WString.h>
#include "Preferences.h"
#include "ArduinoJson.h"

#define VERSION 0.2

//Colors for display
// Newer "GFX Library for Arduino" releases only expose RGB565_xxx color
// macros (bare BLACK/WHITE/... were dropped). Alias the ones we use so the
// rest of the code doesn't need to change.
#define BLACK   RGB565_BLACK
#define WHITE   RGB565_WHITE
#define RED     RGB565_RED
// GREEN and DARKGREY are spelled out: GFX 1.7 changed its own values for them
#define GREEN   RGB565(0, 255, 0)
#define BLUE    RGB565_BLUE
#define YELLOW  RGB565_YELLOW
#define DARKGREY RGB565(123, 125, 123)

#define BACKGROUND BLACK

// GC9A01 panel, wired to the DISPLAY terminal (J3) on the PCB
#define TFT_SCK 18
#define TFT_MOSI 19
#define TFT_RST 20
#define TFT_DC 21
#define TFT_CS 22
#define TFT_BL 23
#define TFT_MISO -1
// Kept well below the panel's limit because the display sits at the end of a
// loose cable. Lower it if the picture shows noise.
#define TFT_SPI_HZ 10000000

// HX711 (on the PCB)
#define HX711_DOUT_PIN 10
#define HX711_SCK_PIN 11

// BOOT button (on the PCB, active low). Once the firmware runs it zeroes the
// scale: it replaces the long-press on the touchscreen, which this panel lacks.
#define TARE_BUTTON_PIN 9
#define TARE_HOLD_MS 2000

// NeoPixel status LED, wired to the LED terminal (J8) on the PCB
#define STATUS_LED_PIN 0

// Raw HX711 counts per kg until the scale is calibrated on the web page.
#define SCALE_CALIBRATION_FACTOR 20710

// Show the scale as stale when the HX711 has given no reading for this long
#define WEIGHT_STALE_MS 15000

extern String getBeerName();
extern void setBeerName(String value);

extern float getBeerSg();
extern void setBeerSg(float value);

extern float getBeerCapacity();
extern void setBeerCapacity(float value);

// Login for firmware updates (ElegantOTA, ArduinoOTA) and /api_password.
// Username is fixed; the password is generated per-device on first boot
// (see getApiPassword()) rather than a single hardcoded default shipped in
// every device running this firmware - so one leaked default doesn't expose
// every BeeTap display. Printed to Serial on every boot for retrieval.
#define API_USERNAME "admin"
extern String getApiPassword();
extern void setApiPassword(String value);

extern int getBeerIBU();
extern void setBeerIBU(int value);

extern int getBeerEBC();
extern void setBeerEBC(int value);

extern float getBeerABV();
extern void setBeerABV(float value);

extern String getFileForEBC();

// MQTT broker settings for the Home Assistant integration (mqtt_ha.cpp).
// Empty host means MQTT is disabled - there's no separate on/off flag.
extern String getMqttHost();
extern void setMqttHost(String value);

extern uint16_t getMqttPort();
extern void setMqttPort(uint16_t value);

extern String getMqttUser();
extern void setMqttUser(String value);

extern String getMqttPassword();
extern void setMqttPassword(String value);

// Zero point of the scale (raw HX711 counts), saved on each tare
extern bool hasScaleOffset();
extern long getScaleOffset();
extern void setScaleOffset(long value);

// Raw HX711 counts per kg, saved on each calibration
extern float getScaleFactor();
extern void setScaleFactor(float value);

#endif
