#ifndef __MQTT_HA_H__
#define __MQTT_HA_H__

// Home Assistant integration over MQTT (discovery + state + a restart
// command). Disabled when no broker host is configured (see config.h).

// Call once, after Wifi is connected.
extern void mqtt_setup();

// Call every loop() iteration - handles (re)connect and periodic publish.
extern void mqtt_loop();

// Call after the broker host/port/user/password are changed from the web UI
// so the new settings take effect without a reboot. Safe to call from any
// task: mqtt_loop() does the reconnecting.
extern void mqtt_reload_config();

#endif
