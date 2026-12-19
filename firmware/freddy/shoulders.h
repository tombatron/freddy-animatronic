// Shoulders: DRV8874 H-bridges with current sense. Position is estimated from drive time and
// corrected at the end stops. With the limit switches wired (rev B, or the rev A bodge, setting
// swMode) the switches mark the ends; without them, the bottom is found by contact detection
// (the current rising as the arm meets the stop) and "up" is set by the raise time.
// Contact detection and the hard trip stay on as backups either way.
#pragma once
#include <Arduino.h>

struct ShoulderInfo {
  float pos;          // estimated position, 0 = rest (down) .. 1 = up
  bool homed;         // position is known (found the bottom since boot / the last fault)
  bool moving;
  const char *phase;  // idle, homing, lifting, lowering, approach
  float amps, peak;   // now (smoothed), and the peak of the current move
  bool sw;            // switches enabled
  bool atHome, atTop; // switch states (debounced; false when switches are off)
};

void shouldersBegin();
void shouldersStep(uint32_t now);
void shoulderTo(int side, float target);   // 0..1; homes first if the position isn't known
void shoulderHome(int side);
void shoulderCalibrate(int side);          // finds the bottom, then times the raise (to the top switch, or for the raise time) and the lower
void shoulderStop(int side);               // brake now
void shouldersStopAll();
ShoulderInfo shoulderInfo(int side);
float shoulderAmpsRaw(int side);
