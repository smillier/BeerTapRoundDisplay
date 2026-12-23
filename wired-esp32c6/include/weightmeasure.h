#ifndef __WEIGHT_MEAS_H__
#define __WEIGHT_MEAS_H__

extern void scale_setup();
// Reads the HX711 and runs a pending tare. Call from loop() only.
extern void scale_loop();
// Requests a tare; scale_loop() carries it out. Safe to call from any task.
extern void scale_calibrate();
extern float getWeight();
extern float getVolume();
extern bool isScaleConnected();
extern bool isWeightStale();

// Demo mode: sweeps getWeight() through the configured keg capacity instead
// of reading the real scale, so the display/web UI can be checked without load
// cells connected. Doesn't persist across reboots.
extern void setDemoMode(bool on);
extern bool isDemoMode();

#endif
