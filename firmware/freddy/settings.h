// Settings saved in flash. The tunable numbers are a table, so the Settings page and the API
// can list, show and change them without knowing each one.
#pragma once
#include <Arduino.h>
#include "config.h"

struct Settings {
  // shoulders (index 0 = right, 1 = left)
  float liftMs[2]    = {4000, 4000};   // how long Raise drives up at liftPct: this sets how high "up" is
  float lowerMs[2]   = {2800, 2800};   // from "up" to the bottom at lowerPct (measured by the arm calibration)
  float liftPct      = 55;             // duty while lifting
  float lowerPct     = 70;             // duty while lowering, until the final approach
  float approachAt   = 0.25f;          // switch to the gentle final approach below this estimated position
  float approachPct  = 35;             // duty for the final approach and for homing
  float homeMaxMs    = 10000;          // give up homing after this long without contact
  float contactRatio = 1.6f;           // contact = current above baseline x this ...
  float contactDelta = 0.4f;           // ... and at least this many amps above it ...
  float contactMs    = 30;             // ... for this long
  float contactAbsA  = 0.6f;           // slow phases: contact above this fraction of the expected stall current
  float tripA        = 2.5f;           // hard trip: sustained above this ...
  float tripMs       = 250;            // ... for this long
  float vmotMin      = 4.5f;           // stop the shoulders if the motor rail stays below this
  float bootHome     = 1;              // 1 = home everything at boot
  float homeAfterMs  = 0;              // after the home switch closes while lowering: stop this long after it (0 = at contact)
  float volume       = 60;             // sound volume, 0-100
  float swMode       = 1;
  float elMin[2]     = {ELBOW_MIN_R, ELBOW_MIN_L};   // elbow out (home) end
  float elMax[2]     = {ELBOW_MAX_R, ELBOW_MAX_L};   // elbow in end              // shoulder switches: 0 = none, 1 = rev A bodge, 2 = rev B
  // eyes
  float eyeTol       = 1.0f;           // a go-to is done within this many degrees
  // eye calibration (set by the calibration sweep)
  bool  eyeCal = false, eyeRightIsMax = true;
  float eyeRight = 0, eyeLeft = 0, eyeCenter = 0;
  float coastUp = 2.0f, coastDown = 2.0f;
  // security
  char  pin[9] = "1987";
};
extern Settings S;

struct SettingDef { const char *key; const char *label; const char *group; float *ptr; float min, max, step; };
extern const SettingDef SETTING_DEFS[];
extern const int SETTING_COUNT;

void settingsLoad();
void settingsSave();                   // the whole table, PIN and eye calibration
bool settingSet(const char *key, float value);   // clamps; false if the key is unknown
void settingsReset();                  // back to defaults (keeps the PIN and eye calibration)
