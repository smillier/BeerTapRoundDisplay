#ifndef __WEIGHT_MEAS_H__
#define __WEIGHT_MEAS_H__

// How full the keg is: weight in kg / gravity = litres, against its capacity
// in litres.
constexpr int kegPercent(float weightKg, float sg, float capacityL)
{
  if (!(weightKg > 0) || !(sg > 0) || !(capacityL > 0))
    return 0;
  float percent = 100 * weightKg / sg / capacityL;
  return percent < 100 ? (int)percent : 100;
}
// Checked on every build
static_assert(kegPercent(10, 1.05, 19) == 50, "gravity turns kg into litres");
static_assert(kegPercent(19, 1, 19) == 100, "full");
static_assert(kegPercent(25, 1, 19) == 100, "overfull stops at 100");
static_assert(kegPercent(0, 1, 19) == 0, "empty");
static_assert(kegPercent(-2, 1, 19) == 0, "keg lifted off");
static_assert(kegPercent(10, 0, 19) == 0, "no gravity");
static_assert(kegPercent(10, 1, 0) == 0, "no capacity");

extern void scale_setup();
// Reads the HX711 and runs a pending tare. Call from loop() only.
extern void scale_loop();
// Requests a tare; scale_loop() carries it out. Safe to call from any task.
// False when the scale has given no recent reading.
extern bool scale_calibrate();
extern float getWeight();
extern int getKegPercent();
extern bool isScaleConnected();
extern bool isWeightStale();

// Demo mode: sweeps getWeight() through the configured keg capacity instead
// of reading the real scale, so the display/web UI can be checked without load
// cells connected. Doesn't persist across reboots.
extern void setDemoMode(bool on);
extern bool isDemoMode();

#endif
