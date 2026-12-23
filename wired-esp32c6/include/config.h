#ifndef __CONFIG_H__
#define __CONFIG_H__

#include <String.h>
#include <WString.h>
#include "Preferences.h"
#include "ArduinoJson.h"

#define VERSION 0.2
#define DEBUG_MODE //Display debug messages in serial. Comment out to disable debug messages
#define TAPDISPLAY_BOARD 0.2

#define CFG_SSID_SIZE     32
#define CFG_PSK_SIZE      64
#define CFG_HOSTNAME_SIZE 16

//MQTT
 #define CFG_MQTT_PROTOCOL_SIZE     5
 #define CFG_MQTT_HOST_SIZE         32
  #define CFG_MQTT_USER_SIZE         32
  #define CFG_MQTT_PASSWORD_SIZE     32
  #define CFG_MQTT_DEFAULT_ACTIVATED false
  #define CFG_MQTT_DEFAULT_PROTOCOL  PSTR("mqtt")
  #define CFG_MQTT_DEFAULT_AUTH      false
  #define CFG_MQTT_DEFAULT_HOST      PSTR("mqtt.local")
  #define CFG_MQTT_DEFAULT_PORT      1883


#define DEFAULT_LED_BRIGHTNESS  50                // 50%

// Port pour l'OTA
#define DEFAULT_OTA_PORT     8266
#define DEFAULT_OTA_AUTH     PSTR("OTA_TapDisplay")
//#define DEFAULT_OTA_AUTH     ""


// Web Interface Configuration Form field names
#define CFG_FORM_SSID     PSTR("ssid")
#define CFG_FORM_PSK      PSTR("psk")
#define CFG_FORM_HOST     PSTR("host")
#define CFG_FORM_AP_PSK   PSTR("ap_psk")
#define CFG_FORM_OTA_AUTH PSTR("ota_auth")
#define CFG_FORM_OTA_PORT PSTR("ota_port")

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
#define MARK_COLOR WHITE
#define SUBMARK_COLOR DARKGREY // LIGHTGREY
#define HOUR_COLOR WHITE
#define MINUTE_COLOR BLUE // LIGHTGREY
#define SECOND_COLOR RED
#define HOP_COLOR GREEN

#define SIXTIETH 0.016666667
#define TWELFTH 0.08333333
#define SIXTIETH_RADIAN 0.10471976
#define TWELFTH_RADIAN 0.52359878
#define RIGHT_ANGLE_RADIAN 1.5707963
#define RIGHT_STOP 5.4977 //7PI/4
#define LEFT_STOP 3.9 //5PI/4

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

// Raw HX711 counts per kg. Depends on the load cells, so calibrate it for each
// scale: new factor = this factor x displayed weight / real weight.
#define SCALE_CALIBRATION_FACTOR 20710

// Show the scale as stale when the HX711 has given no reading for this long
#define WEIGHT_STALE_MS 15000

// Config saved into eeprom
// 1024 bytes total including CRC
typedef struct
{
  char ssid[CFG_SSID_SIZE+1];                       // SSID
  char psk[CFG_PSK_SIZE+1];                         // Pre shared key
  char host[CFG_HOSTNAME_SIZE+1];                   // Hostname
  char ap_psk[CFG_PSK_SIZE+1];                      // Access Point Pre shared key
  char ota_auth[CFG_PSK_SIZE+1];                    // OTA Authentication password
  uint32_t config;                                  // Bit field register
  uint16_t ota_port;                                // OTA port
  uint8_t  led_bright;                              // RGB Led brightness 0-255
  uint16_t oled_type;                               // Display OLED type (1306 or 1106)
  uint8_t  filler[104];                             // in case adding data in config avoiding loosing current conf by bad crc
  #ifdef MOD_EMONCMS
  _emoncms emoncms;                                 // Emoncms configuration
  #else
  uint8_t  filler_emoncms[128];
  #endif
  #ifdef MOD_JEEDOM
  _jeedom  jeedom;                                  // jeedom configuration
  #else
  uint8_t  filler_jeedom[256];
  #endif
  #ifdef MOD_MQTT
    _mqtt    mqtt;                                  // MQTT configuration
  #else
    uint8_t  filler_mqtt[128];
  #endif
  uint8_t  filler1[128];                            //Another filler in case we need more
  uint16_t crc;
} _Config;


// Exported variables/object instancied in main sketch
// ===================================================
extern _Config config;



// Declared exported function from route.cpp
// ===================================================
bool readConfig(bool clear_on_error=true);
bool saveConfig(void);
void resetConfig(void);
void showConfig(void);

extern unsigned long uptime;

extern String getBeerName();
extern void setBeerName(String value);

extern float getBeerSg();
extern void setBeerSg(float value);

extern float getBeerCapacity();
extern void setBeerCapacity(float value);

// Shared credential gating every custom endpoint (setup.cpp) and ElegantOTA.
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

#endif
