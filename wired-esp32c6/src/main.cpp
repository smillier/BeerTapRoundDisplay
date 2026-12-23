/****************************************************************
 *  BeerTap Round Display - wired version
 *  https://github.com/smillier/BeerTapRoundDisplay
 *  One ESP32-C6 reads the load cells and drives the display.
*****************************************************************/
#include "config.h"
#include "setup.h"
#include "weightmeasure.h"
#include "display.h"
#include "mqtt_ha.h"
#include <Arduino.h>
#include <ArduinoOTA.h>
#include <ElegantOTA.h>

static void checkTareButton()
{
    static unsigned long pressedAt = 0; // 0 = not pressed
    if (digitalRead(TARE_BUTTON_PIN) == LOW)
    {
        if (pressedAt == 0)
            pressedAt = millis();
        return;
    }
    bool longPress = pressedAt != 0 && millis() - pressedAt >= TARE_HOLD_MS;
    pressedAt = 0;
    if (longPress)
    {
        // The button sits on the scale, so zero it once the finger is off and
        // the load cells have settled.
        Serial.println("BOOT long-press: tare");
        delay(1000);
        scale_calibrate();
    }
}

void setup(void)
{
    pinMode(TARE_BUTTON_PIN, INPUT_PULLUP);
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
    // Polled in small steps so releasing the button is noticed quickly
    for (int i = 0; i < 15; i++)
    {
        checkTareButton();
        delay(100);
    }
}
