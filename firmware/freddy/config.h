// Build-wide constants. Tunable values live in settings.h (saved in flash, editable from the page).
#pragma once
#include <Arduino.h>

#define FW_VERSION "1.10.0"
extern const char *FW_BUILD;

const char *const HOSTNAME = "freddy";
const char *const AP_SSID = "Freddy";
#ifndef AP_PASS
#define AP_PASS "fazbear1987"
#endif

// Elbow ranges (from the elbow protocol work). Home is the out end of the range. The left
// elbow hunts (twitches) when sent to -700, which is at or past its stop, so it homes at -690.
// Elbow limits: defaults for the settings (fine-tuned on the Settings page), and the hard
// range the settings can't go past (what each servo accepts).
const int ELBOW_MIN_R = -700, ELBOW_MIN_L = -690;
const int ELBOW_MAX_R = 290, ELBOW_MAX_L = -120;
const int ELBOW_HARD_MIN = -700, ELBOW_HARD_MAX_R = 350, ELBOW_HARD_MAX_L = 550;

// Time since t, never negative (a move started later in this pass can be "in the future").
inline uint32_t since(uint32_t t, uint32_t now) { return (int32_t)(now - t) > 0 ? now - t : 0; }

enum Side { RIGHT = 0, LEFT = 1 };
inline const char *sideName(int s) { return s == LEFT ? "left" : "right"; }
