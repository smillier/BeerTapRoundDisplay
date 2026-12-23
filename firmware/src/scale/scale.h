#ifndef __SCALE_H__
#define __SCALE_H__

extern void scale_setup();
// Reads the HX711 and runs a pending tare. Call from loop() only.
extern void scale_loop();
extern bool scale_mode_switch_requested();

#endif
