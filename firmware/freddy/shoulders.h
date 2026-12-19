// Shoulders: DRV8874 H-bridges with current sense. Rev A can't read the limit switches, so
// position is estimated from drive time, and the bottom is found by contact detection: the
// current rising above the move's own running level as the arm meets the stop.
#pragma once
#include <Arduino.h>

struct ShoulderInfo {
  float pos;          // estimated position, 0 = rest (down) .. 1 = up
  bool homed;         // position is known (found the bottom since boot / the last fault)
  bool moving;
  const char *phase;  // idle, homing, lifting, lowering, approach
  float amps, peak;   // now (smoothed), and the peak of the current move
};

void shouldersBegin();
void shouldersStep(uint32_t now);
void shoulderTo(int side, float target);   // 0..1; homes first if the position isn't known
void shoulderHome(int side);
void shoulderCalibrate(int side);          // times a full lift and lower, end stop to end stop
void shoulderStop(int side);               // brake now
void shouldersStopAll();
ShoulderInfo shoulderInfo(int side);
float shoulderAmpsRaw(int side);
