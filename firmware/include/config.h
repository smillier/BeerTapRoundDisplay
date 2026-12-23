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

#ifdef BLUETOOTH_DISPLAY
// ---- Bluetooth display: JCZN ESP32-2424S012 (ESP32-C3, all in one module) ----
#define DISPLAY_MODE "bluetooth"
#define DEVICE_MODEL "ESP32-C3 round display"

// GC9A01 panel. Its reset pin is not broken out: it is reset over SPI.
#define TFT_BL 3
#define TFT_DC 2
#define TFT_CS 10
#define TFT_SCK 6
#define TFT_MOSI 7
#define TFT_MISO -1
#define TFT_RST -1
#define TFT_SPI_HZ GFX_NOT_DEFINED // the library's default

// CST816 capacitive touch controller (I2C)
#define TOUCH_SDA 4
#define TOUCH_SCL 5
#define TOUCH_RST 1
#define TOUCH_INT 0

// How often to look for the scale while it is disconnected
#define BLE_RECONNECT_PERIOD_MS 5000

#else
// ---- Scale board: ESP32-C6 (see hardware/) ----
#define DISPLAY_MODE "wired" // the web page only runs in this mode
#define DEVICE_MODEL "ESP32-C6 wired scale"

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

// BOOT button (on the PCB, active low). Once the firmware runs, a long press
// zeroes the scale and a very long one switches between wired and Bluetooth.
#define BUTTON_PIN 9
#define TARE_HOLD_MS 2000
#define MODE_HOLD_MS 10000 // a multiple of 100

// NeoPixel status LED, wired to the LED terminal (J8) on the PCB
#define STATUS_LED_PIN 0

// Raw HX711 counts per kg until the scale is calibrated on the web page.
#define SCALE_CALIBRATION_FACTOR 20710
#endif

// ---- Bluetooth link: the scale board is the server, the display the client ----
#define BLE_DEVICE_NAME   "BeerTapScale"
#define BLE_SERVICE_UUID  "a1f4e100-3b7a-4f56-9d1b-2f6a9c5e10a0"
#define BLE_WEIGHT_UUID   "a1f4e101-3b7a-4f56-9d1b-2f6a9c5e11a0" // float32 kg, read + notify
// Write a command byte, then read the answer: empty when it worked, or a
// message for the user.
#define BLE_COMMAND_UUID  "a1f4e102-3b7a-4f56-9d1b-2f6a9c5e12a0"
#define BLE_CMD_TARE        0x01
#define BLE_CMD_SWITCH_MODE 0x02
#define BLE_CMD_CALIBRATE   0x03 // followed by the known weight, float32 kg

// Show the scale as stale when there was no new reading for this long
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

#ifdef BLUETOOTH_DISPLAY
// Bluetooth address of the scale this display is paired with. Once set,
// ble_client.cpp only connects to that one, so several scale/display pairs in
// the same room don't mix. Empty: the next scale found is adopted.
extern String getPairedScaleMac();
extern void setPairedScaleMac(String value);
#else
// True: send the weight to a Bluetooth display. False: drive the wired display.
extern bool isBluetoothMode();
extern void setBluetoothMode(bool value);

// Zero point of the scale (raw HX711 counts), saved on each tare
extern bool hasScaleOffset();
extern long getScaleOffset();
extern void setScaleOffset(long value);

// Raw HX711 counts per kg, saved on each calibration
extern float getScaleFactor();
extern void setScaleFactor(float value);
#endif

#endif
