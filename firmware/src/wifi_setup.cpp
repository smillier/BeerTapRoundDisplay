#include <Arduino.h>
#include <WiFiManager.h>
#include "wifi_setup.h"

void connectWifi()
{
  WiFiManager wifiManager;
  //wifiManager.resetSettings();   //reset saved settings
  wifiManager.setAPStaticIPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
  // The portal opens whenever the router can't be reached, e.g. when it boots
  // slower than this board after a power cut. Give up and retry the saved Wifi.
  wifiManager.setConfigPortalTimeout(180);
  if (!wifiManager.autoConnect("TapDisplay_AP"))
  {
    Serial.println("Wifi not connected, restarting");
    ESP.restart();
  }
  Serial.print(F("Connected. Local IP: "));
  Serial.println(WiFi.localIP());
}

void resetWifiSettings()
{
  WiFiManager wifiManager;
  wifiManager.resetSettings();
}
