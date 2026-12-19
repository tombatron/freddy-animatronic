// Inputs: the PIR (an analog level: its output only reaches ~1.3 V on motion), the trigger
// jack (a contact closure to ground), and the motor rail voltage.
#pragma once
#include <Arduino.h>

void inputsBegin();
void inputsStep(uint32_t now);
bool pirMotion();          // debounced
int pirMv();
bool triggerPressed();     // debounced
float vmot();              // volts, smoothed
// Edges since the last call (for triggers, in milestone 2)
bool pirRose();
bool triggerRose();
