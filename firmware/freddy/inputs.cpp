#include "inputs.h"
#include "freddy_pcb_pins.h"

const int PIR_MV = 600;
const uint32_t PIR_DEBOUNCE_MS = 200, TRIG_DEBOUNCE_MS = 30;
const float VMON_DIV = 69.0f / 22.0f;     // 47k / 22k divider

static int pirLevelMv = 0;
static bool pir = false, trig = false, pirEdge = false, trigEdge = false;
static float vm = 0;

void inputsBegin() {
  pinMode(PIN_TRIG, INPUT);               // pull-up and series resistor are on the board
  analogSetAttenuation(ADC_11db);
  vm = analogReadMilliVolts(PIN_VMON) / 1000.0f * VMON_DIV;
}

void inputsStep(uint32_t now) {
  static uint32_t last = 0, pirSince = 0, trigSince = 0;
  if (now - last < 10) return;
  last = now;
  vm += (analogReadMilliVolts(PIN_VMON) / 1000.0f * VMON_DIV - vm) * 0.2f;
  pirLevelMv = analogReadMilliVolts(PIN_PIR);
  bool p = pirLevelMv > PIR_MV;
  if (p == pir) pirSince = now;
  else if (now - pirSince >= PIR_DEBOUNCE_MS) { pir = p; pirSince = now; if (p) pirEdge = true; }
  bool t = digitalRead(PIN_TRIG) == LOW;
  if (t == trig) trigSince = now;
  else if (now - trigSince >= TRIG_DEBOUNCE_MS) { trig = t; trigSince = now; if (t) trigEdge = true; }
}

bool pirMotion() { return pir; }
int pirMv() { return pirLevelMv; }
bool triggerPressed() { return trig; }
float vmot() { return vm; }
bool pirRose() { bool e = pirEdge; pirEdge = false; return e; }
bool triggerRose() { bool e = trigEdge; trigEdge = false; return e; }
