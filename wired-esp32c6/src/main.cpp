/****************************************************************
 *  BeerTap Round Display - wired version
 *  https://github.com/smillier/BeerTapRoundDisplay
 *  One ESP32-C6 reads the load cells and drives the display.
*****************************************************************/
#include "setup.h"
#include "weightmeasure.h"
#include "display.h"
#include "mqtt_ha.h"
#include <Arduino.h>
#include <ArduinoOTA.h>
#include <ElegantOTA.h>

void setup(void)
{
    initialize();
    initWebServer();
}

void loop()
{
    scale_loop();
    refresh_display();
    ArduinoOTA.handle();
    ElegantOTA.loop();
    mqtt_loop();
    delay(1500);
}
