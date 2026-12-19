// Safety: STOP, the boot sequence, and the motor-rail watch. (The watchdog is set up in setup().)
#pragma once
#include <Arduino.h>

void safetyStep(uint32_t now);
void stopAll(const char *why);       // every motor brakes, the elbows hold where they are
void homeAll();                      // elbows home, shoulders find the bottom, eyes to center
bool bootDone();                     // the boot sequence has run (or was skipped)
