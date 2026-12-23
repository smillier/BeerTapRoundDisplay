#ifndef __BLE_SERVER_H__
#define __BLE_SERVER_H__

// Bluetooth mode: sends the weight to a Bluetooth display and carries out its
// commands. See the protocol in config.h.
extern void ble_server_init();
extern void ble_notify_weight();
extern bool ble_server_has_client();

#endif
