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
enum Phase { IDLE, HOMING, LIFT, LOWER, APPROACH, CAL_HOME, CAL_UP, CAL_DOWN, CAL_PAUSE };
static const char *PHASE_NAMES[] = {"idle", "homing", "lifting", "lowering", "approach", "calibrating", "calibrating", "calibrating", "calibrating"};
const uint32_t CAL_LIMIT_MS = 15000;
const uint32_t CAL_PAUSE_MS = 600;   // braked at the top before lowering: reversing a still-turning motor trips the current limit

struct Sh {
  int in1, in2, cs, swHome, swTop;
  bool home = false, top = false;    // debounced switch states
  uint8_t homeN = 0, topN = 0;       // consecutive samples disagreeing with the state
  bool topWarned = false, bothWarned = false, homeOpenLogged = false, homeWas = false;
  Phase phase = IDLE;
  float pos = 0;                     // estimate
  bool homed = false;
  float target = 0, pending = -1;    // pending: a go-to waiting for homing to finish
  float duty = 0, dutyGoal = 0;      // percent
  int dir = 0;                       // +1 lift, -1 lower
  uint32_t startAt = 0, dutyAt = 0, lastSample = 0, homeEdgeAt = 0;   // homeEdgeAt: home switch closed during this lower (0 = not yet)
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
  if (dir > 0 && (s.phase == IDLE || s.dir != dir)) s.homeOpenLogged = false;
  s.phase = p; s.dir = dir; s.dutyGoal = pct;
  if (fresh) { s.duty = softStart ? 0 : pct; s.startAt = now; s.peak = 0; s.homeEdgeAt = 0; }
  else s.duty = pct;
  s.dutyAt = now;
  s.baseReady = false; s.overFor = s.absFor = s.tripFor = 0;
  out(s);
}

// ---- limit switches ----
// Rev A bodge: home = white jumpered to red (3V3), so yellow reads HIGH at home (internal
//   pull-down); top = red shorted to GND at the top, read through 1k on GPIO43/3: LOW = top.
// Rev B: both switches to GND with 10k pull-ups: LOW = closed.
static int swModeNow = -1;
static bool swOn() { return swModeNow > 0; }

static void swPins() {
  int m = (int)S.swMode;
  if (m == swModeNow) return;
  bool first = swModeNow < 0;
  swModeNow = m;
  for (auto &s : sh) {
    s.home = s.top = false; s.homeN = s.topN = 0;
    if (m == 1) { pinMode(s.swHome, INPUT_PULLDOWN); pinMode(s.swTop, INPUT_PULLUP); }
    else if (m == 2) { pinMode(s.swHome, INPUT_PULLUP); pinMode(s.swTop, INPUT_PULLUP); }
  }
  if (!first) logf("shoulder switches: %s", m == 0 ? "off" : m == 1 ? "rev A bodge" : "rev B");
}

static void swRead(Sh &s) {           // every 5 ms; 4 agreeing samples = 20 ms debounce
  if (!swOn()) return;
  bool h = digitalRead(s.swHome) == (swModeNow == 1 ? HIGH : LOW);
  bool t = digitalRead(s.swTop) == LOW;
  s.homeN = h != s.home ? s.homeN + 1 : 0; if (s.homeN >= 4) { s.home = h; s.homeN = 0; }
  s.topN = t != s.top ? s.topN + 1 : 0;    if (s.topN >= 4) { s.top = t; s.topN = 0; }
}

static const char *shName(int side) { return side == LEFT ? "left shoulder" : "right shoulder"; }

float shoulderAmpsRaw(int side) { return analogReadMilliVolts(sh[side].cs) / CS_MV_PER_A; }

void shouldersBegin() {
  sh[RIGHT].in1 = PIN_SH_R_IN1; sh[RIGHT].in2 = PIN_SH_R_IN2; sh[RIGHT].cs = PIN_CS_R;
  sh[LEFT].in1 = PIN_SH_L_IN1;  sh[LEFT].in2 = PIN_SH_L_IN2;  sh[LEFT].cs = PIN_CS_L;
  sh[RIGHT].swHome = PIN_SW_SH_R; sh[RIGHT].swTop = PIN_SW_TOP_R;
  sh[LEFT].swHome = PIN_SW_SH_L;  sh[LEFT].swTop = PIN_SW_TOP_L;
  for (auto &s : sh) {
    ledcAttach(s.in1, 20000, 8);
    ledcAttach(s.in2, 20000, 8);
    halt(s);
  }
  swPins();
  delay(30);
  for (int i = 0; i < 6; i++) { for (auto &s : sh) swRead(s); delay(5); }   // states known before boot homing
}

static void atBottom(int side, const char *how);

void shoulderHome(int side) {
  Sh &s = sh[side];
  s.homed = false;
  // The home switch closes some way above the bottom (it rides a cam), so the bottom itself is
  // still found by contact. With switches: lower at normal power until the switch closes, then gently.
  run(s, HOMING, -1, (swOn() && !s.home) ? S.lowerPct : S.approachPct, true);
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
  if (target >= 1 && swOn() && s.top) { s.pos = 1; return; }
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
  return {s.pos, s.homed, s.phase != IDLE, PHASE_NAMES[s.phase], s.amps, s.peak, swOn(), s.home, s.top};
}

// Reached the bottom: position is known again.
static void atBottom(int side, const char *how) {
  Sh &s = sh[side];
  halt(s);
  bool wasHoming = !s.homed;
  s.pos = 0; s.homed = true;
  if (s.homeEdgeAt) logf("%s shoulder: at rest (%s), %.2f s after the home switch", sideName(side), how, since(s.homeEdgeAt, millis()) / 1000.0f);
  else logf("%s shoulder: at rest (%s)", sideName(side), how);
  if (wasHoming && s.pending >= 0) { float t = s.pending; s.pending = -1; if (t > 0) shoulderTo(side, t); }
}

static void contact(int side, float a, uint32_t now) {
  Sh &s = sh[side];
  // With switches, the bottom is always inside the home switch's zone: a stall while lowering
  // with the home switch open is the start-up effort (e.g. breaking away from the top), not the bottom.
  if (swOn() && s.dir < 0 && !s.home) return;
  switch (s.phase) {
    case HOMING: case APPROACH: atBottom(side, "contact"); break;
    case CAL_HOME:                  // at the bottom: now raise for the raise time
      halt(s); s.pos = 0; s.homed = true;
      run(s, CAL_UP, 1, S.liftPct, true);
      break;
    case CAL_UP:                    // something stopped the raise
      halt(s);
      fault(shName(side), "calibration: blocked while raising at %.2f A", a);
      break;
    case CAL_DOWN: {                // at the bottom again: save the lower time, done
      // The lower is the same as a real one: normal power to the home switch, then gently.
      // Saved as the equivalent time at lower power, which is what the position estimate uses.
      uint32_t t = since(s.startAt, now);
      if (s.homeEdgeAt) {
        uint32_t t1 = since(s.startAt, s.homeEdgeAt), t2 = since(s.homeEdgeAt, now);
        logf("%s: %.2f s to the home switch, then %.2f s gently to the bottom", shName(side), t1 / 1000.0f, t2 / 1000.0f);
        t = t1 + (uint32_t)(t2 * S.approachPct / S.lowerPct);
      }
      halt(s);
      if (t < 500) { s.homed = false; fault(shName(side), "calibration: lower stopped after %.2f s, too soon. Not saved", t / 1000.0f); break; }
      s.pos = 0; s.homed = true;
      S.lowerMs[side] = t;
      settingsSave();
      logf("%s: full raise %.2f s, full lower %.2f s (at %.0f%%). Calibrated.", shName(side), S.liftMs[side] / 1000.0f, t / 1000.0f, S.lowerPct);
      break;
    }
    case LOWER:                     // reached the bottom sooner than the estimate said
      atBottom(side, "contact, early: the lower time may be too long");
      break;
    case LIFT:
      halt(s);
      if (s.pos > 0.85f) { s.pos = 1; logf("%s shoulder: hit the top (lift time may be too long)", sideName(side)); }
      else fault(shName(side), "blocked while lifting at %.2f A", a);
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
  if (side == RIGHT) swPins();       // follows the setting
  swRead(s);
  bool homeEdge = swOn() && s.home && !s.homeWas;   // just closed
  s.homeWas = s.home;
  if (swOn() && s.home && s.top) {   // can't both be closed: wiring fault (reported once)
    if (s.phase != IDLE) { halt(s); s.homed = false; }
    if (!s.bothWarned) { s.bothWarned = true; fault(shName(side), "home and top switches both closed: check the switch wiring"); }
    return;
  }
  s.bothWarned = false;
  if (s.phase == IDLE) return;
  if (a > s.peak) s.peak = a;

  // soft start
  if (s.duty < s.dutyGoal) {
    s.duty = min(s.dutyGoal, s.dutyGoal * since(s.startAt, now) / (float)RAMP_MS);
    out(s);
  }

  // position estimate, scaled by the duty actually applied
  if (s.dir > 0) s.pos += dt / S.liftMs[side] * (s.duty / S.liftPct);
  else if (s.dir < 0) s.pos -= dt / S.lowerMs[side] * (s.duty / S.lowerPct);
  s.pos = constrain(s.pos, 0.0f, 1.0f);
  if ((s.phase == APPROACH || s.phase == HOMING || s.phase == CAL_HOME) && s.pos < 0.02f) s.pos = 0.02f;   // 0 only on contact

  // hard trip
  s.tripFor = a > S.tripA ? s.tripFor + dt : 0;
  if (s.tripFor >= S.tripMs) {
    halt(s); s.homed = false;
    fault(shName(side), "over current (%.2f A); position unknown, will re-home", a);
    return;
  }

  // end stop switches
  uint32_t running0 = since(s.startAt, now);
  if (swOn()) {
    // home switch closing while lowering: nearly there, finish gently to contact
    if (s.dir < 0 && homeEdge && (s.phase == LOWER || s.phase == HOMING || s.phase == APPROACH || s.phase == CAL_DOWN) && !s.homeEdgeAt) {
      s.homeEdgeAt = now ? now : 1;
      if (s.phase == LOWER && s.target == 0) run(s, APPROACH, -1, S.approachPct, false);
      else if (s.phase == HOMING || s.phase == CAL_DOWN) run(s, s.phase, -1, S.approachPct, false);   // finish gently
    }
    // optional: rest a set time after the switch instead of at contact
    if (s.homeEdgeAt && S.homeAfterMs > 0 && (s.phase == APPROACH || s.phase == HOMING) &&
        since(s.homeEdgeAt, now) >= S.homeAfterMs) { atBottom(side, "time after switch"); return; }
    if (s.dir > 0 && s.top) {
      bool cal = s.phase == CAL_UP;  // (halt() resets the phase)
      halt(s); s.pos = 1;
      logf("%s: at the top switch, %.2f s into the raise", shName(side), running0 / 1000.0f);
      if (cal) {
        if (running0 < 800) { fault(shName(side), "calibration: top switch after %.2f s, too soon. Not saved", running0 / 1000.0f); return; }
        S.liftMs[side] = running0;
        s.phase = CAL_PAUSE; s.startAt = now;   // braked; CAL_DOWN starts after the pause
      }
      return;
    }
    if (s.dir > 0 && !s.home && !s.homeOpenLogged) {
      s.homeOpenLogged = true;
      logf("%s: home switch opened %.2f s into the raise", shName(side), running0 / 1000.0f);
    }
  }

  // contact detection
  uint32_t inDuty = since(s.dutyAt, now);
  // Slow phases (they may start already against the stop, where the "running" current is the
  // stall current, so a baseline can't help): contact when the current stays near what a
  // stalled motor would draw at this duty. Lowering at low power draws far less.
  bool slow = s.phase == APPROACH || s.phase == HOMING || s.phase == CAL_HOME || (s.phase == CAL_DOWN && s.homeEdgeAt);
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
      if (swOn() && s.target >= 1) {  // drive to the top switch, with a time limit
        if (running > S.liftMs[side] * 1.5f + 500) {
          halt(s); s.pos = 1;
          if (!s.topWarned) { s.topWarned = true; logf("%s: top switch not seen, stopped on time (check the top switch wire)", shName(side)); }
        }
      } else if (s.pos >= s.target - 0.005f) { halt(s); if (s.target >= 1) s.pos = 1; }
      else if (running > S.liftMs[side] * 2.5f) { halt(s); fault(shName(side), "lift took too long"); }
      break;
    case LOWER:
      if (s.target > 0 && s.pos <= s.target + 0.005f) halt(s);
      else if (s.target == 0 && s.pos <= S.approachAt) run(s, APPROACH, -1, S.approachPct, false);
      else if (running > S.lowerMs[side] * 2.5f) { halt(s); s.homed = false; fault(shName(side), "lower took too long; will re-home"); }
      break;
    case APPROACH: {
      float expect = S.approachAt * S.lowerMs[side] * (S.lowerPct / S.approachPct);
      if (inDuty > expect * 2.5f + 2000) { halt(s); s.homed = false; fault(shName(side), "no contact at the bottom; will re-home"); }
      break;
    }
    case CAL_PAUSE:
      if (running >= CAL_PAUSE_MS) run(s, CAL_DOWN, -1, S.lowerPct, true);
      break;
    case CAL_UP:
      if (swOn()) {                   // raising to the top switch
        if (running > CAL_LIMIT_MS) { halt(s); fault(shName(side), "calibration: top switch not reached in %.0f s", CAL_LIMIT_MS / 1000.0f); }
      } else if (running >= S.liftMs[side]) { halt(s); s.pos = 1; s.phase = CAL_PAUSE; s.startAt = now; }   // raised for the raise time
      break;
    case CAL_HOME: case CAL_DOWN:
      if (running > (s.phase == CAL_HOME ? S.homeMaxMs : CAL_LIMIT_MS)) { halt(s); fault(shName(side), "calibration: no end stop found"); }
      break;
    case HOMING:
      if (running > S.homeMaxMs) { halt(s); fault(shName(side), "homing: no contact within %.0f s", S.homeMaxMs / 1000); }
      break;
    default: break;
  }
}

void shouldersStep(uint32_t now) { stepOne(RIGHT, now); stepOne(LEFT, now); }
