// Eyes: a one-direction motor turns a cam disc (TB6612 A); an AS5600 on the Qwiic port reads
// the eye angle. Ported from freddy_head_web v6: one-sweep calibration, five positions,
// forward-only seeks that brake early by the learned coast.
#pragma once
#include <Arduino.h>

struct EyeInfo {
  bool sensor;        // AS5600 answers on I2C
  bool magnet;        // and sees the magnet
  bool calibrated;
  float angle;        // raw sensor angle, degrees
  float pct;          // -100 full left .. 100 full right (when calibrated)
  const char *phase;  // idle, seeking, sweeping, calibrating
};

void eyesBegin();
void eyesStep(uint32_t now);
void eyesTo(float pct);            // -100..100
void eyesSweep(bool on);           // stock-style continuous sweep; off = go to center
void eyesCalibrate();
void eyesSwap();                   // swap which end is left and right
void eyesStop();
EyeInfo eyesInfo();
