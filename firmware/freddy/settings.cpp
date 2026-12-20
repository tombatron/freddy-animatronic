#include "settings.h"
#include <Preferences.h>

Settings S;
static Preferences prefs;

const SettingDef SETTING_DEFS[] = {
  {"homeAft",   "Rest: stop this long after the home switch (ms, 0 = at contact)", "Shoulders", &S.homeAfterMs, 0, 3000, 50},
  {"swMode",    "Shoulder switches: 0 none, 1 rev A bodge, 2 rev B", "Shoulders", &S.swMode, 0, 2, 1},
  {"liftMsR",   "Right arm: raise time (ms); with switches, measured to the top", "Shoulders", &S.liftMs[0], 500, 10000, 100},
  {"liftMsL",   "Left arm: raise time (ms); with switches, measured to the top",  "Shoulders", &S.liftMs[1], 500, 10000, 100},
  {"lowerMsR",  "Right arm: lower time (ms), measured", "Shoulders", &S.lowerMs[0],  500, 10000, 100},
  {"lowerMsL",  "Left arm: lower time (ms), measured",  "Shoulders", &S.lowerMs[1],  500, 10000, 100},
  {"liftPct",   "Lift power (%)",                      "Shoulders", &S.liftPct,     20, 100, 1},
  {"lowerPct",  "Lower power (%)",                     "Shoulders", &S.lowerPct,    20, 100, 1},
  {"apprAt",    "Gentle approach below position",      "Shoulders", &S.approachAt,  0.05f, 0.8f, 0.05f},
  {"apprPct",   "Approach and homing power (%)",       "Shoulders", &S.approachPct, 15, 60, 1},
  {"homeMax",   "Homing timeout (ms)",                 "Shoulders", &S.homeMaxMs,   2000, 20000, 500},
  {"cRatio",    "Contact: current x baseline",         "Contact",   &S.contactRatio, 1.1f, 4, 0.1f},
  {"cDelta",    "Contact: amps above baseline",        "Contact",   &S.contactDelta, 0.1f, 2, 0.05f},
  {"cMs",       "Contact: for (ms)",                   "Contact",   &S.contactMs,   5, 300, 5},
  {"cAbsF",     "Contact (slow): fraction of stall current", "Contact", &S.contactAbsA, 0.2f, 1, 0.05f},
  {"tripA",     "Hard trip (A)",                       "Contact",   &S.tripA,       1, 3.5f, 0.1f},
  {"tripMs",    "Hard trip: for (ms)",                 "Contact",   &S.tripMs,      50, 1000, 10},
  {"vmotMin",   "Stop shoulders below VMOT (V)",       "Safety",    &S.vmotMin,     3.5f, 6.5f, 0.1f},
  {"bootHome",  "Home everything at boot (1 = yes)",   "Safety",    &S.bootHome,    0, 1, 1},
  {"elMinR",    "Right elbow: out (home) limit",       "Elbows",    &S.elMin[0],    ELBOW_HARD_MIN, ELBOW_HARD_MAX_R, 5},
  {"elMaxR",    "Right elbow: in limit",               "Elbows",    &S.elMax[0],    ELBOW_HARD_MIN, ELBOW_HARD_MAX_R, 5},
  {"elMinL",    "Left elbow: out (home) limit",        "Elbows",    &S.elMin[1],    ELBOW_HARD_MIN, ELBOW_HARD_MAX_L, 5},
  {"elMaxL",    "Left elbow: in limit",                "Elbows",    &S.elMax[1],    ELBOW_HARD_MIN, ELBOW_HARD_MAX_L, 5},
  {"volume",    "Sound volume (%)",                    "Sound",     &S.volume,      0, 100, 5},
  {"eyeTol",    "Eye go-to tolerance (degrees)",       "Eyes",      &S.eyeTol,      0.5f, 5, 0.1f},
};
const int SETTING_COUNT = sizeof SETTING_DEFS / sizeof SETTING_DEFS[0];

void settingsLoad() {
  prefs.begin("freddy", false);
  for (int i = 0; i < SETTING_COUNT; i++) {
    const SettingDef &d = SETTING_DEFS[i];
    *d.ptr = constrain(prefs.getFloat(d.key, *d.ptr), d.min, d.max);
  }
  S.eyeCal = prefs.getBool("eCal", false);
  S.eyeRightIsMax = prefs.getBool("eRMax", true);
  S.eyeRight = prefs.getFloat("eR", 0);
  S.eyeLeft = prefs.getFloat("eL", 0);
  S.eyeCenter = prefs.getFloat("eC", 0);
  S.coastUp = prefs.getFloat("eCU", 2.0f);
  S.coastDown = prefs.getFloat("eCD", 2.0f);
  String p = prefs.getString("pin", S.pin);
  strlcpy(S.pin, p.c_str(), sizeof S.pin);
}

void settingsSave() {
  for (int i = 0; i < SETTING_COUNT; i++) prefs.putFloat(SETTING_DEFS[i].key, *SETTING_DEFS[i].ptr);
  prefs.putBool("eCal", S.eyeCal);
  prefs.putBool("eRMax", S.eyeRightIsMax);
  prefs.putFloat("eR", S.eyeRight);
  prefs.putFloat("eL", S.eyeLeft);
  prefs.putFloat("eC", S.eyeCenter);
  prefs.putFloat("eCU", S.coastUp);
  prefs.putFloat("eCD", S.coastDown);
  prefs.putString("pin", S.pin);
}

bool settingSet(const char *key, float value) {
  for (int i = 0; i < SETTING_COUNT; i++) {
    const SettingDef &d = SETTING_DEFS[i];
    if (strcmp(d.key, key) == 0) {
      *d.ptr = constrain(value, d.min, d.max);
      prefs.putFloat(d.key, *d.ptr);
      return true;
    }
  }
  return false;
}

void settingsReset() {
  Settings fresh;
  for (int i = 0; i < SETTING_COUNT; i++) {
    const SettingDef &d = SETTING_DEFS[i];
    *d.ptr = *(float *)((uint8_t *)&fresh + ((uint8_t *)d.ptr - (uint8_t *)&S));
  }
  settingsSave();
}
