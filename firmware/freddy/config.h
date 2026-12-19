// Build-wide constants. Tunable values live in settings.h (saved in flash, editable from the page).
#pragma once
#include <Arduino.h>

#define FW_VERSION "1.3.7"
extern const char *FW_BUILD;

const char *const HOSTNAME = "freddy";
const char *const AP_SSID = "Freddy";
#ifndef AP_PASS
#define AP_PASS "fazbear1987"
#endif

// Elbow ranges (from the elbow protocol work). Home is the out end of the range. The left
// elbow hunts (twitches) when sent to -700, which is at or past its stop, so it homes at -690.
const int ELBOW_MIN_R = -700, ELBOW_MIN_L = -690;
const int ELBOW_MAX_R = 290, ELBOW_MAX_L = -120;

// Time since t, never negative (a move started later in this pass can be "in the future").
inline uint32_t since(uint32_t t, uint32_t now) { return (int32_t)(now - t) > 0 ? now - t : 0; }

enum Side { RIGHT = 0, LEFT = 1 };
inline const char *sideName(int s) { return s == LEFT ? "left" : "right"; }
