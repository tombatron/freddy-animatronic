// Elbows: smart servo modules on one-way 9600-baud serial lines (docs/elbow-protocol.md).
// No feedback, so the position reported is the last one commanded.
#pragma once
#include <Arduino.h>

void elbowsBegin();
void elbowsStep(uint32_t now);
void elbowTo(int side, int pos, int ms);   // clamped to the arm's range
int elbowPos(int side);
int elbowMin(int side);                    // home (the out end)
int elbowMax(int side);
void elbowsHold();                          // stop the keep-alive (the elbows stay where they are)
