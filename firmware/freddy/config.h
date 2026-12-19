// Build-wide constants. Tunable values live in settings.h (saved in flash, editable from the page).
#pragma once
#include <Arduino.h>

#define FW_VERSION "1.0.0"
extern const char *FW_BUILD;

const char *const HOSTNAME = "freddy";
const char *const AP_SSID = "Freddy";
#ifndef AP_PASS
#define AP_PASS "fazbear1987"
#endif

// Elbow ranges (from the elbow protocol work): home is -700 on both arms.
const int ELBOW_HOME = -700;
const int ELBOW_MAX_R = 350, ELBOW_MAX_L = 550;

// Time since t, never negative (a move started later in this pass can be "in the future").
inline uint32_t since(uint32_t t, uint32_t now) { return (int32_t)(now - t) > 0 ? now - t : 0; }

enum Side { RIGHT = 0, LEFT = 1 };
inline const char *sideName(int s) { return s == LEFT ? "left" : "right"; }
