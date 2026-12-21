#ifndef __DISPLAY_H__
#define __DISPLAY_H__
#include <cstdint>
#include <String.h>
#include <WString.h>

class AsyncWebServerRequest;

extern void display_init();
extern void refresh_display();
void updateMeter();
void updateScaleStatus();
void clearDynamicZones();
int ringMeter(int value, int vmin, int vmax, int x, int y, int r, char *units, uint8_t scheme);

// Dumps the current frame as raw RGB565 pixels (X-Display-Width/Height
// headers give the dimensions) - a diagnostic endpoint, not used by the web
// UI. Needs no camera to check what the round display actually looks like.
extern void sendDisplayScreenshot(AsyncWebServerRequest *request);

#endif