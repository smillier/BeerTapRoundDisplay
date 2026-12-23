#include "mqtt_ha.h"
#include "config.h"
#include "weightmeasure.h"
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

// Home Assistant discovery (https://www.home-assistant.io/integrations/mqtt/)
// - one retained config message per entity under homeassistant/<component>/...
// so entities auto-appear in HA with no manual YAML. State/availability
// topics live under beertap/<device id>/...

static WiFiClient wifiClient;
static PubSubClient mqttClient(wifiClient);
static String deviceId;    // e.g. "beertap_aabbccddeeff"
static String topicPrefix; // e.g. "beertap/aabbccddeeff"
static String availabilityTopic;
static String restartCommandTopic;
// PubSubClient::setServer() keeps the raw char* it's given rather than
// copying it, so the String backing it must outlive the connection - a
// temporary's .c_str() here would dangle by the time connect() runs.
static String mqttHostCache;
static unsigned long lastReconnectAttempt = 0;
static unsigned long lastStatePublish = 0;
static volatile bool reloadRequested = false;

static const unsigned long RECONNECT_PERIOD_MS = 5000;
static const unsigned long PUBLISH_PERIOD_MS = 5000;

static void mqttCallback(char *topic, byte *payload, unsigned int length)
{
  if (restartCommandTopic.equals(topic))
  {
    mqttClient.publish(availabilityTopic.c_str(), "offline", true);
    delay(100);
    ESP.restart();
  }
}

static void initIdentity()
{
  String mac = WiFi.macAddress();
  mac.replace(":", "");
  mac.toLowerCase();
  deviceId = "beertap_" + mac;
  topicPrefix = "beertap/" + mac;
  availabilityTopic = topicPrefix + "/status";
  restartCommandTopic = topicPrefix + "/restart/set";
}

// Publishes one retained Home Assistant discovery config for a sensor,
// binary_sensor or button entity.
static void publishDiscovery(const char *component, const char *objectId, const char *name,
                              const char *deviceClass, const char *unit, bool isCommand)
{
  StaticJsonDocument<640> doc;
  doc["name"] = name;
  doc["unique_id"] = deviceId + "_" + objectId;
  doc["availability_topic"] = availabilityTopic;
  if (isCommand)
  {
    doc["command_topic"] = topicPrefix + "/" + objectId + "/set";
    doc["payload_press"] = "PRESS";
  }
  else
  {
    doc["state_topic"] = topicPrefix + "/" + objectId + "/state";
  }
  if (deviceClass && deviceClass[0])
    doc["device_class"] = deviceClass;
  if (unit && unit[0])
    doc["unit_of_measurement"] = unit;
  if (strcmp(component, "binary_sensor") == 0)
  {
    doc["payload_on"] = "ON";
    doc["payload_off"] = "OFF";
  }

  JsonObject device = doc.createNestedObject("device");
  device.createNestedArray("identifiers").add(deviceId);
  device["name"] = "BeerTap Display";
  device["manufacturer"] = "BeerTap";
  device["model"] = "ESP32-C6 wired scale";
  device["sw_version"] = String(VERSION);

  String payload;
  serializeJson(doc, payload);
  String configTopic = "homeassistant/" + String(component) + "/" + deviceId + "/" + objectId + "/config";
  mqttClient.publish(configTopic.c_str(), payload.c_str(), true);
}

static void publishAllDiscovery()
{
  publishDiscovery("sensor", "weight", "Keg weight", "weight", "kg", false);
  publishDiscovery("binary_sensor", "scale_connected", "Scale connected", "connectivity", "", false);
  publishDiscovery("sensor", "beer_name", "Beer name", "", "", false);
  publishDiscovery("sensor", "beer_abv", "Beer ABV", "", "%", false);
  publishDiscovery("sensor", "beer_ibu", "Beer IBU", "", "", false);
  publishDiscovery("sensor", "beer_ebc", "Beer EBC", "", "", false);
  publishDiscovery("sensor", "beer_sg", "Beer SG", "", "", false);
  publishDiscovery("button", "restart", "Restart display", "restart", "", true);
}

static void publishStates()
{
  mqttClient.publish((topicPrefix + "/weight/state").c_str(), String(getWeight(), 2).c_str(), true);
  mqttClient.publish((topicPrefix + "/scale_connected/state").c_str(),
                      (isScaleConnected() && !isWeightStale()) ? "ON" : "OFF", true);
  mqttClient.publish((topicPrefix + "/beer_name/state").c_str(), getBeerName().c_str(), true);
  mqttClient.publish((topicPrefix + "/beer_abv/state").c_str(), String(getBeerABV(), 1).c_str(), true);
  mqttClient.publish((topicPrefix + "/beer_ibu/state").c_str(), String(getBeerIBU()).c_str(), true);
  mqttClient.publish((topicPrefix + "/beer_ebc/state").c_str(), String(getBeerEBC()).c_str(), true);
  mqttClient.publish((topicPrefix + "/beer_sg/state").c_str(), String(getBeerSg(), 3).c_str(), true);
}

static bool mqttEnabled()
{
  return getMqttHost().length() > 0;
}

static bool reconnect()
{
  String user = getMqttUser();
  String pass = getMqttPassword();
  bool ok = user.length() > 0
                ? mqttClient.connect(deviceId.c_str(), user.c_str(), pass.c_str(), availabilityTopic.c_str(), 0, true, "offline")
                : mqttClient.connect(deviceId.c_str(), availabilityTopic.c_str(), 0, true, "offline");

  if (ok)
  {
    mqttClient.publish(availabilityTopic.c_str(), "online", true);
    mqttClient.subscribe(restartCommandTopic.c_str());
    publishAllDiscovery();
    publishStates();
  }
  return ok;
}

void mqtt_setup()
{
  initIdentity();
  mqttClient.setBufferSize(640); // default 256 is too small for discovery payloads
  // Default MQTT_SOCKET_TIMEOUT is 15s, and connect()/publish() block for up
  // to that long - with everything else (OTA, display, scale) sharing this same
  // single-threaded loop(), an unreachable broker would otherwise starve them.
  mqttClient.setSocketTimeout(2);
  mqttClient.setCallback(mqttCallback);
}

void mqtt_reload_config()
{
  reloadRequested = true;
}

void mqtt_loop()
{
  if (reloadRequested)
  {
    reloadRequested = false;
    if (mqttClient.connected())
      mqttClient.disconnect();
    lastReconnectAttempt = 0; // reconnect now instead of waiting out the period
  }

  if (!mqttEnabled() || WiFi.status() != WL_CONNECTED)
    return;

  if (!mqttClient.connected())
  {
    unsigned long now = millis();
    if (now - lastReconnectAttempt >= RECONNECT_PERIOD_MS)
    {
      lastReconnectAttempt = now;
      mqttHostCache = getMqttHost();
      mqttClient.setServer(mqttHostCache.c_str(), getMqttPort());
      reconnect();
    }
    return;
  }

  mqttClient.loop();

  unsigned long now = millis();
  if (now - lastStatePublish >= PUBLISH_PERIOD_MS)
  {
    lastStatePublish = now;
    publishStates();
  }
}
