#ifndef __WEIGHT_MEAS_H__
#define __WEIGHT_MEAS_H__

// How full the keg is: weight in kg / gravity = litres, against its capacity
// in litres.
constexpr int kegPercent(float weightKg, float sg, float capacityL)
{
  // One expression: the Bluetooth display is built as C++11
  return !(weightKg > 0 && sg > 0 && capacityL > 0) ? 0
         : weightKg / sg >= capacityL               ? 100
                                                    : (int)(100 * weightKg / sg / capacityL);
}
// Checked on every build
static_assert(kegPercent(10, 1.05, 19) == 50, "gravity turns kg into litres");
static_assert(kegPercent(19, 1, 19) == 100, "full");
static_assert(kegPercent(25, 1, 19) == 100, "overfull stops at 100");
static_assert(kegPercent(0, 1, 19) == 0, "empty");
static_assert(kegPercent(-2, 1, 19) == 0, "keg lifted off");
static_assert(kegPercent(10, 0, 19) == 0, "no gravity");
static_assert(kegPercent(10, 1, 0) == 0, "no capacity");

// Counts per kg for a known weight, or 0 when the scale barely moved (about
// 50 g with typical cells) or moved the wrong way.
constexpr float calibrationFactor(float counts, float knownKg)
{
  return counts >= 1000 && knownKg > 0 ? counts / knownKg : 0;
}
static_assert(calibrationFactor(41420, 2) == 20710, "counts per kg");
static_assert(calibrationFactor(100, 2) == 0, "no weight added");
static_assert(calibrationFactor(-41420, 2) == 0, "weight goes down under load");
static_assert(calibrationFactor(41420, 0) == 0, "no known weight");

// Everything below is safe to call from any task. Functions that return a
// const char* give null when it worked, or a message for the user.
extern float getWeight();
extern int getKegPercent();
extern bool isScaleConnected();
extern bool isWeightStale();

// Demo mode: sweeps getWeight() through the configured keg capacity instead
// of reading the real scale, so the display/web UI can be checked without a
// scale. Doesn't persist across reboots.
extern void setDemoMode(bool on);
extern bool isDemoMode();

// The link to the load cells. Each board has its own version: the scale board
// reads its HX711 (scale/hx711.cpp), the Bluetooth display asks the scale
// board (display/ble_client.cpp).
extern float scale_weight();
extern bool scale_connected();
extern unsigned long scale_last_reading(); // millis(), 0 = none yet
// Zeroes the scale
extern const char *scale_tare();
// Calibrates from a known weight added since the last tare, and saves it
extern const char *scale_set_known_weight(float knownKg);
// Restarts the scale board in its other mode (wired display or Bluetooth)
extern const char *scale_switch_mode();

#endif
