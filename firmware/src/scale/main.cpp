/****************************************************************
 *  BeerTap Round Display - scale board (ESP32-C6)
 *  https://github.com/smillier/BeerTapRoundDisplay
 *  Reads the load cells, then either drives a wired display itself or sends
 *  the weight to a Bluetooth display (src/display).
*****************************************************************/
#include "config.h"
#include "setup.h"
#include "scale.h"
#include "ble_server.h"
#include "weightmeasure.h"
#include "display.h"
#include "mqtt_ha.h"
#include <Arduino.h>
#include <ArduinoOTA.h>
#include <ElegantOTA.h>
#include <WiFi.h>

static bool bluetoothMode;
static volatile unsigned long buttonHeldMs = 0;

// Any light means the board has power. Blue comes from setup().
static void updateStatusLed()
{
    if (buttonHeldMs >= MODE_HOLD_MS)
        return; // buttonTask() is showing purple
    if (!isScaleConnected() || isWeightStale())
        rgbLedWrite(STATUS_LED_PIN, 40, 0, 0); // red: scale not answering
    else if (bluetoothMode && !ble_server_has_client())
        rgbLedWrite(STATUS_LED_PIN, 0, 0, 40); // blue: waiting for the display
    else if (!bluetoothMode && WiFi.status() != WL_CONNECTED)
        rgbLedWrite(STATUS_LED_PIN, 40, 15, 0); // orange: Wifi lost
    else
        rgbLedWrite(STATUS_LED_PIN, 0, 25, 0); // green: all good
}

// Its own task, so the button also works while setup() waits for Wifi. That is
// how a new board gets into Bluetooth mode without ever joining a network.
static void buttonTask(void *)
{
    for (;;)
    {
        if (scale_mode_switch_requested())
        {
            delay(1000); // let the web or Bluetooth reply out first
            setBluetoothMode(!bluetoothMode);
            ESP.restart();
        }
        if (digitalRead(BUTTON_PIN) == LOW)
        {
            buttonHeldMs += 100;
            if (buttonHeldMs == MODE_HOLD_MS)
                rgbLedWrite(STATUS_LED_PIN, 30, 0, 40); // purple: let go to switch
        }
        else
        {
            // Acting on release: BOOT held during a restart would start the
            // chip in its USB flashing mode.
            if (buttonHeldMs >= MODE_HOLD_MS)
                scale_switch_mode();
            else if (buttonHeldMs >= TARE_HOLD_MS)
            {
                // The button sits on the scale, so let the load cells settle
                Serial.println("BOOT long-press: tare");
                delay(1000);
                scale_tare();
            }
            buttonHeldMs = 0;
        }
        delay(100);
    }
}

void setup(void)
{
    Serial.begin(115200);
    bluetoothMode = isBluetoothMode();
    Serial.println(bluetoothMode ? "Bluetooth display mode" : "Wired display mode");

    // Blue stays on while initialize() waits for Wifi: the LED keeps its colour
    rgbLedWrite(STATUS_LED_PIN, 0, 0, 40);
    pinMode(BUTTON_PIN, INPUT_PULLUP);
    xTaskCreate(buttonTask, "button", 4096, nullptr, 1, nullptr);

    // Before the display and Wifi: Wifi can take minutes after a power cut,
    // and one reading lets the first picture show the real level.
    scale_setup();
    scale_loop();

    if (bluetoothMode)
        ble_server_init();
    else
    {
        initialize();
        initWebServer();
    }
}

void loop()
{
    scale_loop();
    updateStatusLed();
    if (bluetoothMode)
        ble_notify_weight();
    else
    {
        refresh_display();
        ArduinoOTA.handle();
        ElegantOTA.loop();
        mqtt_loop();
    }
    delay(1500);
}
