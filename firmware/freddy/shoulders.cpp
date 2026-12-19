#include "shoulders.h"
#include "config.h"
#include "settings.h"
#include "events.h"
#include "inputs.h"
#include "freddy_pcb_pins.h"

const float CS_MV_PER_A = 1120.0f;   // Pololu DRV8874 carrier: 2.49k on CS -> 1.12 V/A
const uint32_t SAMPLE_MS = 5;
const uint32_t RAMP_MS = 150;        // soft start: duty ramps up over this
const uint32_t SETTLE_MS = 250;      // after a start or a duty change: no baseline yet
const uint32_t ABS_AFTER_MS = 150;   // start-up surge is over by now (slow phases: absolute check)
const float MOTOR_OHMS = 2.0f;       // shoulder motor winding, measured

// Calibration: find the bottom gently, raise for the raise time (no top stop involved: lifting
// current is close to stall, so the top can't be told apart reliably), then time the lower to
// the bottom, where contact is clear.
enum Phase { IDLE, HOMING, LIFT, LOWER, APPROACH, CAL_HOME, CAL_UP, CAL_DOWN };
static const char *PHASE_NAMES[] = {"idle", "homing", "lifting", "lowering", "approach", "calibrating", "calibrating", "calibrating"};
const uint32_t CAL_LIMIT_MS = 15000;

struct Sh {
  int in1, in2, cs;
  Phase phase = IDLE;
  float pos = 0;                     // estimate
  bool homed = false;
  float target = 0, pending = -1;    // pending: a go-to waiting for homing to finish
  float duty = 0, dutyGoal = 0;      // percent
  int dir = 0;                       // +1 lift, -1 lower
  uint32_t startAt = 0, dutyAt = 0, lastSample = 0;
  float base = 0; bool baseReady = false;
  uint32_t overFor = 0, absFor = 0, tripFor = 0;
  float amps = 0, peak = 0;
} sh[2];

static void out(Sh &s) {
  if (s.dir == 0) { ledcWrite(s.in1, 255); ledcWrite(s.in2, 255); return; }   // brake
  // Slow decay: hold one input high, pulse the other between low (drive) and high (brake).
  int brake = 255 - constrain((int)lroundf(s.duty * 2.55f), 0, 255);
  if (s.dir > 0) { ledcWrite(s.in1, 255); ledcWrite(s.in2, brake); }
  else           { ledcWrite(s.in2, 255); ledcWrite(s.in1, brake); }
}

static void halt(Sh &s) {
  s.phase = IDLE; s.dir = 0; s.duty = s.dutyGoal = 0;
  out(s);
}

static void run(Sh &s, Phase p, int dir, float pct, bool softStart) {
  uint32_t now = millis();
  bool fresh = s.phase == IDLE || s.dir != dir;
  s.phase = p; s.dir = dir; s.dutyGoal = pct;
  if (fresh) { s.duty = softStart ? 0 : pct; s.startAt = now; s.peak = 0; }
  else s.duty = pct;
  s.dutyAt = now;
  s.baseReady = false; s.overFor = s.absFor = s.tripFor = 0;
  out(s);
}

float shoulderAmpsRaw(int side) { return analogReadMilliVolts(sh[side].cs) / CS_MV_PER_A; }

void shouldersBegin() {
  sh[RIGHT].in1 = PIN_SH_R_IN1; sh[RIGHT].in2 = PIN_SH_R_IN2; sh[RIGHT].cs = PIN_CS_R;
  sh[LEFT].in1 = PIN_SH_L_IN1;  sh[LEFT].in2 = PIN_SH_L_IN2;  sh[LEFT].cs = PIN_CS_L;
  for (auto &s : sh) {
    ledcAttach(s.in1, 20000, 8);
    ledcAttach(s.in2, 20000, 8);
    halt(s);
  }
}

void shoulderHome(int side) {
  Sh &s = sh[side];
  s.homed = false;
  run(s, HOMING, -1, S.approachPct, true);
  logf("%s shoulder: homing", sideName(side));
}

void shoulderCalibrate(int side) {
  Sh &s = sh[side];
  s.pending = -1;
  halt(s);
  run(s, CAL_HOME, -1, S.approachPct, true);
  logf("%s shoulder: calibrating (find bottom, raise, time the lower)", sideName(side));
}

void shoulderTo(int side, float target) {
  Sh &s = sh[side];
  target = constrain(target, 0.0f, 1.0f);
  if (!s.homed) {                    // find the bottom first, then go
    s.pending = target;
    if (s.phase != HOMING) shoulderHome(side);
    return;
  }
  s.pending = -1;
  s.target = target;
  if (target > s.pos + 0.02f) run(s, LIFT, 1, S.liftPct, true);
  else if (target < s.pos - 0.02f || target == 0) {
    if (target == 0 && s.pos <= S.approachAt) run(s, APPROACH, -1, S.approachPct, true);
    else run(s, LOWER, -1, S.lowerPct, true);
  }
}

void shoulderStop(int side) { sh[side].pending = -1; halt(sh[side]); }
void shouldersStopAll() { shoulderStop(RIGHT); shoulderStop(LEFT); }

ShoulderInfo shoulderInfo(int side) {
  Sh &s = sh[side];
  return {s.pos, s.homed, s.phase != IDLE, PHASE_NAMES[s.phase], s.amps, s.peak};
}

// Reached the bottom: position is known again.
static void atBottom(int side, const char *how) {
  Sh &s = sh[side];
  halt(s);
  bool wasHoming = !s.homed;
  s.pos = 0; s.homed = true;
  logf("%s shoulder: at rest (%s)", sideName(side), how);
  if (wasHoming && s.pending >= 0) { float t = s.pending; s.pending = -1; if (t > 0) shoulderTo(side, t); }
}

static void contact(int side, float a, uint32_t now) {
  Sh &s = sh[side];
  switch (s.phase) {
    case HOMING: case APPROACH: atBottom(side, "contact"); break;
    case CAL_HOME:                  // at the bottom: now raise for the raise time
      halt(s); s.pos = 0; s.homed = true;
      run(s, CAL_UP, 1, S.liftPct, true);
      break;
    case CAL_UP:                    // something stopped the raise
      halt(s);
      fault(side == LEFT ? "left shoulder" : "right shoulder", "calibration: blocked while raising at %.2f A", a);
      break;
    case CAL_DOWN: {                // at the bottom again: save the lower time, done
      uint32_t t = since(s.startAt, now);
      halt(s);
      if (t < 500) { s.homed = false; fault(side == LEFT ? "left shoulder" : "right shoulder", "calibration: lower stopped after %.2f s, too soon. Not saved", t / 1000.0f); break; }
      s.pos = 0; s.homed = true;
      S.lowerMs[side] = t;
      settingsSave();
      logf("%s shoulder: lower from up takes %.2f s at %.0f%%. Calibrated.", sideName(side), t / 1000.0f, S.lowerPct);
      break;
    }
    case LOWER:                     // reached the bottom sooner than the estimate said
      atBottom(side, "contact, early: the lower time may be too long");
      break;
    case LIFT:
      halt(s);
      if (s.pos > 0.85f) { s.pos = 1; logf("%s shoulder: hit the top (lift time may be too long)", sideName(side)); }
      else fault(side == LEFT ? "left shoulder" : "right shoulder", "blocked while lifting at %.2f A", a);
      break;
    default: break;
  }
}

static void stepOne(int side, uint32_t now) {
  Sh &s = sh[side];
  if (now - s.lastSample < SAMPLE_MS) return;
  uint32_t dt = s.lastSample ? now - s.lastSample : SAMPLE_MS;
  s.lastSample = now;
  float a = shoulderAmpsRaw(side);
  s.amps += (a - s.amps) * 0.2f;
  if (s.phase == IDLE) return;
  if (a > s.peak) s.peak = a;

  // soft start
  if (s.duty < s.dutyGoal) {
    s.duty = min(s.dutyGoal, s.dutyGoal * since(s.startAt, now) / (float)RAMP_MS);
    out(s);
  }

  // position estimate, scaled by the duty actually applied
  if (s.dir > 0) s.pos += dt / S.liftMs[side] * (s.duty / S.liftPct);
  else s.pos -= dt / S.lowerMs[side] * (s.duty / S.lowerPct);
  s.pos = constrain(s.pos, 0.0f, 1.0f);
  if ((s.phase == APPROACH || s.phase == HOMING || s.phase == CAL_HOME) && s.pos < 0.02f) s.pos = 0.02f;   // 0 only on contact

  // hard trip
  s.tripFor = a > S.tripA ? s.tripFor + dt : 0;
  if (s.tripFor >= S.tripMs) {
    halt(s); s.homed = false;
    fault(side == LEFT ? "left shoulder" : "right shoulder", "over current (%.2f A); position unknown, will re-home", a);
    return;
  }

  // contact detection
  uint32_t inDuty = since(s.dutyAt, now);
  // Slow phases (they may start already against the stop, where the "running" current is the
  // stall current, so a baseline can't help): contact when the current stays near what a
  // stalled motor would draw at this duty. Lowering at low power draws far less.
  bool slow = s.phase == APPROACH || s.phase == HOMING || s.phase == CAL_HOME;
  if (slow && inDuty >= ABS_AFTER_MS) {
    float stall = s.duty / 100.0f * vmot() / MOTOR_OHMS;
    s.absFor = a > S.contactAbsA * stall ? s.absFor + dt : 0;
    if (s.absFor >= 2 * S.contactMs) { contact(side, a, now); return; }
  }
  if (inDuty < SETTLE_MS) {
    // no baseline yet
  } else {
    if (!s.baseReady) { s.base = a; s.baseReady = true; }
    float thr = max(s.base * S.contactRatio, s.base + S.contactDelta);
    if (a > thr) {
      s.overFor += dt;
      if (s.overFor >= S.contactMs) { contact(side, a, now); return; }
    } else {
      s.overFor = 0;
      s.base += (a - s.base) * 0.05f;   // learn the running level only while not over
    }
  }

  // phase ends
  uint32_t running = since(s.startAt, now);
  switch (s.phase) {
    case LIFT:
      if (s.pos >= s.target - 0.005f) { halt(s); if (s.target >= 1) s.pos = 1; }
      else if (running > S.liftMs[side] * 2.5f) { halt(s); fault(side == LEFT ? "left shoulder" : "right shoulder", "lift took too long"); }
      break;
    case LOWER:
      if (s.target > 0 && s.pos <= s.target + 0.005f) halt(s);
      else if (s.target == 0 && s.pos <= S.approachAt) run(s, APPROACH, -1, S.approachPct, false);
      else if (running > S.lowerMs[side] * 2.5f) { halt(s); s.homed = false; fault(side == LEFT ? "left shoulder" : "right shoulder", "lower took too long; will re-home"); }
      break;
    case APPROACH: {
      float expect = S.approachAt * S.lowerMs[side] * (S.lowerPct / S.approachPct);
      if (inDuty > expect * 2.5f + 2000) { halt(s); s.homed = false; fault(side == LEFT ? "left shoulder" : "right shoulder", "no contact at the bottom; will re-home"); }
      break;
    }
    case CAL_UP:                    // raised for the raise time: now time the lower
      if (running >= S.liftMs[side]) { halt(s); s.pos = 1; run(s, CAL_DOWN, -1, S.lowerPct, true); }
      break;
    case CAL_HOME: case CAL_DOWN:
      if (running > (s.phase == CAL_HOME ? S.homeMaxMs : CAL_LIMIT_MS)) { halt(s); fault(side == LEFT ? "left shoulder" : "right shoulder", "calibration: no end stop found"); }
      break;
    case HOMING:
      if (running > S.homeMaxMs) { halt(s); fault(side == LEFT ? "left shoulder" : "right shoulder", "homing: no contact within %.0f s", S.homeMaxMs / 1000); }
      break;
    default: break;
  }
}

void shouldersStep(uint32_t now) { stepOne(RIGHT, now); stepOne(LEFT, now); }
