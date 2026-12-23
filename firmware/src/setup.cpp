
#include "setup.h"
#include "FS.h"
#include <SPIFFS.h>
#include <WiFi.h>

#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <ElegantOTA.h>
#include <WiFiClient.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include "wifi_setup.h"
#include "weightmeasure.h"
#include "display.h"
#include "mqtt_ha.h"
AsyncWebServer server(80);
#include "config.h"
#include "Preferences.h"
#ifdef BLUETOOTH_DISPLAY
#include "display/ble_client.h"
#endif

// Only changing the update password needs a login. The rest of the web page is
// open to the local network on purpose.
static bool checkAuth(AsyncWebServerRequest *request)
{
  if (!request->authenticate(API_USERNAME, getApiPassword().c_str()))
  {
    request->requestAuthentication();
    return false;
  }
  return true;
}

static void sendResult(AsyncWebServerRequest *request, const char *error)
{
  if (error)
    request->send(400, "text/plain", error);
  else
    request->send(204);
}

void initialize()
{
  Serial.println("\n");
  Serial.println("Init display");

  String apiPassword = getApiPassword();
  Serial.println("-----------------------------------------------------");
  Serial.println("OTA login - username: " API_USERNAME);
  Serial.println("OTA login - password: " + apiPassword);
  Serial.println("(change it with POST /api_password)");
  Serial.println("-----------------------------------------------------");

  // Screen first: Wifi can take minutes after a power cut, and the screen
  // doesn't need it. Without the files only the beer picture is missing.
  if (!SPIFFS.begin())
    Serial.println("SPIFFS Mount Failed");
  display_init();

  // Must run before MDNS.begin(): mDNS needs an active network interface,
  // which doesn't exist yet on a fresh boot until WiFi actually connects
  // (or the WiFiManager captive portal is used to configure it).
  connectWifi();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Adresse IP: ");
    Serial.println(WiFi.localIP());
  }

  mqtt_setup();

  //mDNS Responder
  // Set up mDNS responder:
    // - the argument is the name without ".local", which mDNS adds itself
    // Not fatal: the web UI, OTA, display and scale all work fine over the
    // plain IP address even if the .local name never registers (e.g. a name
    // clash with a second display on the same network).
    if (!MDNS.begin("BeerTapDisplay")) {
        Serial.println("Error setting up MDNS responder! (continuing without it)");
    } else {
        Serial.println("mDNS responder started");
    }

    Serial.println("TCP server started");

    // Add service to MDNS-SD
    MDNS.addService("http", "tcp", 80);
    //----------------------------------------------------OTA
  Serial.println("Starting OTA...");

 ArduinoOTA
    .onStart([]() {
      String type;
      if (ArduinoOTA.getCommand() == U_FLASH)
        type = "sketch";
      else // U_SPIFFS
        type = "filesystem";

      // NOTE: if updating SPIFFS this would be the place to unmount SPIFFS using SPIFFS.end()
      Serial.println("Start updating " + type);
    })
    .onEnd([]() {
      Serial.println("\nEnd");
    })
    .onProgress([](unsigned int progress, unsigned int total) {
      Serial.printf("Progress: %u%%\r", (progress / (total / 100)));
    })
    .onError([](ota_error_t error) {
      Serial.printf("Error[%u]: ", error);
      if (error == OTA_AUTH_ERROR) Serial.println("Auth Failed");
      else if (error == OTA_BEGIN_ERROR) Serial.println("Begin Failed");
      else if (error == OTA_CONNECT_ERROR) Serial.println("Connect Failed");
      else if (error == OTA_RECEIVE_ERROR) Serial.println("Receive Failed");
      else if (error == OTA_END_ERROR) Serial.println("End Failed");
    });

    // Same credential as the web UI/ElegantOTA - this is a separate OTA
    // channel (the pio/Arduino-IDE "upload over WiFi" protocol, port 8266)
    // that was otherwise just as unauthenticated as the web-based one.
    ArduinoOTA.setPassword(apiPassword.c_str());
    // ArduinoOTA registers its own mDNS name, replacing the one set above
    ArduinoOTA.setHostname("BeerTapDisplay");
    ArduinoOTA.begin();

    ElegantOTA.begin(&server, API_USERNAME, apiPassword.c_str());    // Start ElegantOTA
  server.begin();
  Serial.println("Serveur actif!");
}


void initWebServer()
{
   //----------------------------------------------------SERVER
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request)
            { request->send(SPIFFS, "/index.html", "text/html"); });

  server.on("/style.css", HTTP_GET, [](AsyncWebServerRequest *request)
            { request->send(SPIFFS, "/style.css", "text/css"); });

  server.on("/app.js", HTTP_GET, [](AsyncWebServerRequest *request)
            { request->send(SPIFFS, "/app.js", "text/javascript"); });

  server.on("/display_screenshot", HTTP_GET, [](AsyncWebServerRequest *request)
            { sendDisplayScreenshot(request); });

  server.on("/heap", HTTP_GET, [](AsyncWebServerRequest *request)
            { request->send(200, "text/plain", String(ESP.getFreeHeap()) + " / " + String(ESP.getMaxAllocHeap()) + " max block"); });

  server.on("/demo_mode", HTTP_POST, [](AsyncWebServerRequest *request)
            {
              if (request->hasParam("demo_mode", true))
                setDemoMode(request->getParam("demo_mode", true)->value() == "1");
              request->send(204);
            });

  server.on("/weight", HTTP_GET, [](AsyncWebServerRequest *request)
            {
              float sensorValue = getWeight();
              //int val = analogRead(capteurPression);
              String Value = String(sensorValue);
              request->send(200, "text/plain", Value);
              Serial.println(Value);
            });

  // On the Bluetooth display these three are passed on to the scale board
  server.on("/tare", HTTP_POST, [](AsyncWebServerRequest *request)
            {
              sendResult(request, scale_tare());
            });

  // Restarts the scale board in its other mode (wired display or Bluetooth)
  server.on("/switch_mode", HTTP_POST, [](AsyncWebServerRequest *request)
            {
              sendResult(request, scale_switch_mode());
            });

  server.on("/calibrate", HTTP_POST, [](AsyncWebServerRequest *request)
            {
              float kg = 0;
              if (request->hasParam("known_weight", true))
                kg = request->getParam("known_weight", true)->value().toFloat();
              sendResult(request, scale_set_known_weight(kg));
            });

  // Reports whether the scale is giving readings, and how it is connected
  server.on("/scale_status", HTTP_GET, [](AsyncWebServerRequest *request)
            {
              String json = "{\"connected\":";
              json += isScaleConnected() ? "true" : "false";
              json += ",\"stale\":";
              json += isWeightStale() ? "true" : "false";
              json += ",\"percent\":" + String(getKegPercent());
              json += ",\"mode\":\"" DISPLAY_MODE "\"";
#ifdef BLUETOOTH_DISPLAY
              json += ",\"pairedMac\":\"" + ble_client_get_paired_mac() + "\"";
#endif
              json += "}";
              request->send(200, "application/json", json);
            });

#ifdef BLUETOOTH_DISPLAY
  // Forgets the paired scale so the next one found is adopted
  server.on("/reset_pairing", HTTP_POST, [](AsyncWebServerRequest *request)
            {
              ble_client_reset_pairing();
              request->send(204);
            });
#endif

  server.on("/beer_name", HTTP_POST, [](AsyncWebServerRequest *request)
            {
              if (request->hasParam("beer_name", true))
              {
                String message;
                message = request->getParam("beer_name", true)->value();
                // Capped so it can't overflow /beer_profile's fixed-size JSON buffer
                if (message.length() > 40)
                  message = message.substring(0, 40);
                setBeerName(message);
                Serial.println("beer_name");
              }
              request->send(204);
            });

    server.on("/beer_ibu", HTTP_POST, [](AsyncWebServerRequest *request)
            {
              if (request->hasParam("beer_ibu", true))
              {
                String message;
                message = request->getParam("beer_ibu", true)->value();
                setBeerIBU(message.toInt());
                Serial.println("beer_ibu");
              }
              int ibu = getBeerIBU();
              String Value = String(ibu);
                Serial.println(Value);
              request->send(200, "text/plain", Value);
              //request->send(204);
            });
   server.on("/beer_ebc", HTTP_POST, [](AsyncWebServerRequest *request)
            {
              if (request->hasParam("beer_ebc", true))
              {
                String message;
                message = request->getParam("beer_ebc", true)->value();
                setBeerEBC(message.toInt());
                Serial.println("beer_ebc");
              }
              int EBC = getBeerEBC();
              Serial.println((String)EBC);
              request->send(200, "text/plain", (String)EBC);
            });
   server.on("/beer_abv", HTTP_POST, [](AsyncWebServerRequest *request)
            {
              if (request->hasParam("beer_abv", true))
              {
                String message;
                message = request->getParam("beer_abv", true)->value();
                setBeerABV(message.toFloat());
                Serial.println("beer_abv");
              }
              request->send(200, "text/plain", (String)getBeerABV());
            });
    server.on("/beer_sg", HTTP_POST, [](AsyncWebServerRequest *request)
            {
              if (request->hasParam("beer_sg", true))
              {
                float sg = request->getParam("beer_sg", true)->value().toFloat();
                if (!(sg > 0)) // also catches NaN
                {
                  request->send(400, "text/plain", "Specific gravity must be above 0");
                  return;
                }
                setBeerSg(sg);
                Serial.println("beer_sg");
              }
              request->send(200, "text/plain", (String)getBeerSg());
            });

  server.on("/beer_capacity", HTTP_POST, [](AsyncWebServerRequest *request)
            {
              float capacity = getBeerCapacity();
              if (request->hasParam("beer_capacity", true))
              {
                String message = request->getParam("beer_capacity", true)->value();
                if (message.toFloat() != 0.0)
                  capacity = message.toFloat();
                setBeerCapacity(capacity);
              }
              request->send(200, "text/plain", (String)capacity);
            });

  // Single read of the whole beer profile, used by the web UI to populate
  // its form on load instead of a POST-with-no-params per field.
  server.on("/beer_profile", HTTP_GET, [](AsyncWebServerRequest *request)
            {
              StaticJsonDocument<256> doc;
              doc["name"] = getBeerName();
              doc["sg"] = getBeerSg();
              doc["ibu"] = getBeerIBU();
              doc["ebc"] = getBeerEBC();
              doc["abv"] = getBeerABV();
              doc["capacity"] = getBeerCapacity();
              String json;
              serializeJson(doc, json);
              request->send(200, "application/json", json);
            });

  server.on("/restart", HTTP_POST, [](AsyncWebServerRequest *request)
            {
              request->send(204);
              delay(300);
              ESP.restart();
            });

  // Clears saved Wifi credentials and reboots into the TapDisplay_AP portal
  server.on("/reset_wifi", HTTP_POST, [](AsyncWebServerRequest *request)
            {
              request->send(204);
              resetWifiSettings();
              delay(300);
              ESP.restart();
            });

  // Lets the owner set a memorable password in place of the random one
  // generated and printed to Serial on first boot, then restarts. Requires the
  // *current* password. Not on the web page.
  server.on("/api_password", HTTP_POST, [](AsyncWebServerRequest *request)
            {
              if (!checkAuth(request)) return;
              if (request->hasParam("api_password", true))
              {
                String newPassword = request->getParam("api_password", true)->value();
                if (newPassword.length() >= 8)
                {
                  setApiPassword(newPassword);
                  // ElegantOTA and ArduinoOTA only read it at boot. Restart
                  // once the reply is out.
                  request->onDisconnect([]() { ESP.restart(); });
                  request->send(204);
                  return;
                }
                request->send(400, "text/plain", "Password must be at least 8 characters");
                return;
              }
              request->send(400, "text/plain", "Missing api_password");
            });

  // Home Assistant MQTT broker settings. Password is never echoed back in
  // the GET response, and is left unchanged by POST unless a new one is sent.
  server.on("/mqtt_config", HTTP_GET, [](AsyncWebServerRequest *request)
            {
              StaticJsonDocument<192> doc;
              doc["host"] = getMqttHost();
              doc["port"] = getMqttPort();
              doc["user"] = getMqttUser();
              String json;
              serializeJson(doc, json);
              request->send(200, "application/json", json);
            });

  server.on("/mqtt_config", HTTP_POST, [](AsyncWebServerRequest *request)
            {
              if (request->hasParam("mqtt_host", true))
                setMqttHost(request->getParam("mqtt_host", true)->value());
              if (request->hasParam("mqtt_port", true))
                setMqttPort(request->getParam("mqtt_port", true)->value().toInt());
              if (request->hasParam("mqtt_user", true))
                setMqttUser(request->getParam("mqtt_user", true)->value());
              if (request->hasParam("mqtt_password", true) && request->getParam("mqtt_password", true)->value().length() > 0)
                setMqttPassword(request->getParam("mqtt_password", true)->value());
              mqtt_reload_config();
              request->send(204);
            });
}

