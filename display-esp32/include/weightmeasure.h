#ifndef __WEIGHT_MEAS_H__
#define __WEIGHT_MEAS_H__

extern void scale_setup();
extern void scale_calibrate();
extern float getWeight();
extern float getVolume();
extern bool isScaleConnected();
extern bool isWeightStale();

// Demo mode: sweeps getWeight() through the configured keg capacity instead
// of reading the real BLE scale, so the display/web UI can be checked and
// photographed without a scale connected. Doesn't persist across reboots.
extern void setDemoMode(bool on);
extern bool isDemoMode();

#endif
