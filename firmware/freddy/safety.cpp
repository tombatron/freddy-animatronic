#include "safety.h"
#include "config.h"
#include "settings.h"
#include "events.h"
#include "shoulders.h"
#include "elbows.h"
#include "eyes.h"
#include "inputs.h"
#include "show.h"
#include "audio.h"

const uint32_t BOOT_WAIT_MS = 2000;   // nothing moves until WiFi is up and this long has passed
const uint32_t SAG_MS = 200;

static bool booted = false;
static uint32_t netUpAt = 0;
extern bool netUp();                  // web.cpp

void stopAll(const char *why) {
  showStop(why);
  shouldersStopAll();
  audioStop();
  eyesStop();
  elbowsHold();
  logf("STOP (%s)", why);
}

void homeAll() {
  elbowTo(RIGHT, elbowMin(RIGHT), 1500);
  elbowTo(LEFT, elbowMin(LEFT), 1500);
  shoulderTo(RIGHT, 0);
  shoulderTo(LEFT, 0);
  EyeInfo e = eyesInfo();
  if (e.magnet && e.calibrated) eyesTo(0);
  logf("homing everything");
}

bool bootDone() { return booted; }

void safetyStep(uint32_t now) {
  if (!booted) {
    if (!netUp()) return;
    if (!netUpAt) netUpAt = now;
    if (now - netUpAt < BOOT_WAIT_MS) return;
    booted = true;
    if (S.bootHome >= 0.5f) homeAll();
    else logf("boot: home at boot is off, nothing moved");
  }

  // Motor rail sagging: the adapter is struggling. Stop the shoulders (the big load).
  static uint32_t lowFor = 0, last = 0;
  uint32_t dt = last ? now - last : 0;
  last = now;
  bool moving = shoulderInfo(RIGHT).moving || shoulderInfo(LEFT).moving;
  lowFor = (moving && vmot() < S.vmotMin) ? lowFor + dt : 0;
  if (lowFor >= SAG_MS) {
    lowFor = 0;
    shouldersStopAll();
    fault("power", "motor rail sagged to %.1f V: shoulders stopped", vmot());
  }
}
