/****************************************************************
 *  BeerTap Round Display - Bluetooth display (ESP32-C3)
 *  https://github.com/smillier/BeerTapRoundDisplay
 *  Shows the weight sent by the scale board (src/scale) over Bluetooth.
*****************************************************************/
#include "config.h"
#include "setup.h"
#include "ble_client.h"
#include "display.h"
#include "touch.h"
#include "mqtt_ha.h"
#include <Arduino.h>
#include <ArduinoOTA.h>
#include <ElegantOTA.h>

void setup(void)
{
    Serial.begin(115200);
    initialize();
    initWebServer();
    ble_client_init();
    touch_init();
}

void loop()
{
    ble_client_loop();
    refresh_display();
    ArduinoOTA.handle();
    ElegantOTA.loop();
    mqtt_loop();

    // Polled in small steps so touches aren't missed in between
    for (int i = 0; i < 20; i++)
    {
        touch_loop();
        delay(100);
    }
}
