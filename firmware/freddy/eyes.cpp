#include "eyes.h"
#include <Wire.h>
#include "config.h"
#include "settings.h"
#include "events.h"
#include "freddy_pcb_pins.h"

const uint8_t AS5600 = 0x36;
const float EDGE_MARGIN = 2.5f;            // targets stay this far inside the measured ends
const uint32_t CAL_RUN_MS = 6300;          // about 1.5 turns of the cam disc
const uint32_t SWEEP_LIMIT_MS = 120000;    // a forgotten sweep stops by itself
const uint32_t SEEK_LIMIT_MS = 10000;

enum Phase { IDLE, SEEK, SWEEP, CAL_RUN, CAL_SETTLE };
static const char *PHASE_NAMES[] = {"idle", "seeking", "sweeping", "calibrating", "calibrating"};
static Phase phase = IDLE;
static uint32_t phaseAt = 0;

// ---------------------------------------------------------------- sensor
static struct {
  bool found = false;
  uint8_t status = 0;
  uint16_t raw = 0, lastRaw = 0;
  bool haveLast = false;
  float unwrapped = 0, turnMin = 0, turnMax = 0;
  uint32_t lastPoll = 0, lastProbe = 0;
} enc;

static bool magnetOk() { return enc.found && (enc.status & 0x20); }
static float angNow() { return enc.raw * 360.0f / 4096; }

static bool asRead(uint8_t reg, uint8_t *buf, int n) {
  Wire.beginTransmission(AS5600);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)AS5600, n) != n) return false;
  for (int i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}

static void poll(uint32_t now) {            // 200 Hz while it answers, look for it once a second
  if (now - enc.lastPoll < 5) return;
  enc.lastPoll = now;
  if (!enc.found && now - enc.lastProbe < 1000) return;
  enc.lastProbe = now;
  uint8_t a[3];
  if (!asRead(0x0B, a, 3)) { if (enc.found) logf("eyes: AS5600 lost on I2C"); enc.found = false; return; }
  if (!enc.found) logf("eyes: AS5600 found");
  enc.found = true;
  enc.status = a[0];
  enc.raw = ((a[1] & 0x0F) << 8) | a[2];
  if (!(enc.status & 0x20)) return;
  if (enc.haveLast) {
    int d = (int)enc.raw - (int)enc.lastRaw;
    if (d > 2048) d -= 4096;
    if (d < -2048) d += 4096;
    enc.unwrapped += d * 360.0f / 4096;
    enc.turnMin = min(enc.turnMin, enc.unwrapped);
    enc.turnMax = max(enc.turnMax, enc.unwrapped);
  }
  enc.lastRaw = enc.raw; enc.haveLast = true;
}

// ---------------------------------------------------------------- angles
static float norm360(float a) { a = fmodf(a, 360.0f); return a < 0 ? a + 360.0f : a; }
static float wrap180(float a) { a = fmodf(a + 180.0f, 360.0f); if (a < 0) a += 360.0f; return a - 180.0f; }
static float rightSign() { return wrap180(S.eyeRight - S.eyeLeft) >= 0 ? 1.0f : -1.0f; }
static float relOf(float deg) { return wrap180(deg - S.eyeCenter) * rightSign(); }
static float rangeR() { return relOf(S.eyeRight); }
static float rangeL() { return -relOf(S.eyeLeft); }
static float pctOf(float deg) {
  float rel = relOf(deg);
  return rel >= 0 ? 100.0f * rel / max(1.0f, rangeR()) : 100.0f * rel / max(1.0f, rangeL());
}
static float degOfPct(float pct) {
  pct = constrain(pct, -100.0f, 100.0f);
  float rel = pct >= 0 ? pct / 100.0f * rangeR() : pct / 100.0f * rangeL();
  rel = constrain(rel, -rangeL() + EDGE_MARGIN, rangeR() - EDGE_MARGIN);
  return norm360(S.eyeCenter + rel * rightSign());
}
static bool calValid() { return S.eyeCal && rangeR() > 5 && rangeL() > 5; }

// ---------------------------------------------------------------- motor
static void drive() { ledcWrite(PIN_EYE_M1, 255); ledcWrite(PIN_EYE_M2, 0); }   // forward, full power
static void brake() { ledcWrite(PIN_EYE_M1, 255); ledcWrite(PIN_EYE_M2, 255); }

// ---------------------------------------------------------------- seek (forward only)
static struct {
  float target = 0;
  bool coasting = false;
  uint32_t checkAt = 0, coastAt = 0;
  float lastAng = 0, brakeAng = 0, lastStill = 0;
  int moving = 0, brakeMoving = 0, retries = 0;
} sk;

static void seekStart(float target) {
  sk.target = norm360(target);
  float err = wrap180(sk.target - angNow());
  if (fabsf(err) <= S.eyeTol) { phase = IDLE; return; }
  uint32_t now = millis();
  sk.coasting = false; sk.retries = 0; sk.moving = 0;
  sk.checkAt = now; sk.lastAng = angNow();
  phase = SEEK; phaseAt = now;
  drive();
}

static void seekStep(uint32_t now) {
  float ang = angNow();
  float err = wrap180(sk.target - ang);
  if (since(phaseAt, now) > SEEK_LIMIT_MS) { brake(); phase = IDLE; fault("eyes", "go-to timed out %.1f degrees off (motor powered?)", err); return; }
  if (!sk.coasting) {
    if (since(sk.checkAt, now) >= 20) {
      float m = wrap180(ang - sk.lastAng);
      sk.moving = m > 0.05f ? 1 : m < -0.05f ? -1 : 0;
      sk.lastAng = ang; sk.checkAt = now;
    }
    float coast = sk.moving > 0 ? S.coastUp : S.coastDown;
    if (sk.moving != 0 && (sk.moving > 0) == (err > 0) && fabsf(err) <= coast + S.eyeTol * 0.3f) {
      brake();
      sk.coasting = true; sk.coastAt = now; sk.checkAt = now;
      sk.brakeAng = ang; sk.brakeMoving = sk.moving; sk.lastStill = ang;
    }
    return;
  }
  if (since(sk.checkAt, now) < 40) return;
  sk.checkAt = now;
  if (fabsf(wrap180(ang - sk.lastStill)) > 0.1f && since(sk.coastAt, now) < 500) { sk.lastStill = ang; return; }
  float coasted = fabsf(wrap180(ang - sk.brakeAng));                // learn the coast
  float &c = sk.brakeMoving > 0 ? S.coastUp : S.coastDown;
  c = constrain(0.7f * c + 0.3f * coasted, 0.2f, 10.0f);
  if (fabsf(err) > max(S.eyeTol, 3.0f) && sk.retries < 1) {          // landed badly: once more round
    sk.retries++;
    sk.coasting = false; sk.lastAng = ang; sk.moving = 0;
    drive();
    return;
  }
  phase = IDLE;
}

// ---------------------------------------------------------------- commands
void eyesBegin() {
  ledcAttach(PIN_EYE_M1, 20000, 8);
  ledcAttach(PIN_EYE_M2, 20000, 8);
  brake();
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 400000);
  Wire.setTimeOut(5);
}

void eyesStop() { brake(); phase = IDLE; }

void eyesTo(float pct) {
  if (!magnetOk()) { fault("eyes", "no angle reading (AS5600 or magnet)"); return; }
  if (!calValid()) { fault("eyes", "not calibrated: run Calibrate in Settings"); return; }
  seekStart(degOfPct(pct));
}

void eyesSweep(bool on) {
  if (on) {
    phase = SWEEP; phaseAt = millis();
    drive();
  } else if (phase == SWEEP) {
    brake(); phase = IDLE;
    if (magnetOk() && calValid()) seekStart(degOfPct(0));
  }
}

void eyesCalibrate() {
  if (!magnetOk()) { fault("eyes", "calibrate: no angle reading (AS5600 or magnet)"); return; }
  enc.unwrapped = enc.turnMin = enc.turnMax = 0; enc.haveLast = false;
  phase = CAL_RUN; phaseAt = millis();
  logf("eyes: calibrating (about 1.5 turns of the cam disc)");
  drive();
}

void eyesSwap() {
  S.eyeRightIsMax = !S.eyeRightIsMax;
  float t = S.eyeRight; S.eyeRight = S.eyeLeft; S.eyeLeft = t;
  settingsSave();
  logf("eyes: left and right swapped");
}

static void calFinish() {
  float travel = enc.turnMax - enc.turnMin;
  if (travel < 20 || travel > 200) { fault("eyes", "calibrate: only %.0f degrees of travel seen. Did the eyes move?", travel); return; }
  float start = angNow() - enc.unwrapped;                     // sensor angle where the sweep began
  float hi = norm360(start + enc.turnMax), lo = norm360(start + enc.turnMin);
  S.eyeRight = S.eyeRightIsMax ? hi : lo;
  S.eyeLeft = S.eyeRightIsMax ? lo : hi;
  S.eyeCenter = norm360(lo + wrap180(hi - lo) / 2);
  S.eyeCal = true;
  settingsSave();
  logf("eyes: calibrated, %.0f degrees of travel", travel);
  seekStart(degOfPct(0));
}

void eyesStep(uint32_t now) {
  poll(now);
  uint32_t in = since(phaseAt, now);
  switch (phase) {
    case SEEK:
      if (!magnetOk()) { brake(); phase = IDLE; fault("eyes", "lost the angle reading while moving"); break; }
      seekStep(now);
      break;
    case SWEEP:
      if (in > SWEEP_LIMIT_MS) { eyesSweep(false); logf("eyes: sweep stopped after 2 minutes"); }
      break;
    case CAL_RUN:
      if (in >= CAL_RUN_MS) { brake(); phase = CAL_SETTLE; phaseAt = now; }
      break;
    case CAL_SETTLE:
      if (in >= 400) { phase = IDLE; calFinish(); }
      break;
    default: break;
  }
}

EyeInfo eyesInfo() {
  bool cal = calValid();
  return {enc.found, magnetOk(), cal, angNow(), (cal && magnetOk()) ? pctOf(angNow()) : 0, PHASE_NAMES[phase]};
}
