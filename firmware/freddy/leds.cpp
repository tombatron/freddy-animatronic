#include "leds.h"
#include "freddy_pcb_pins.h"

const char *LED_EFFECT_NAMES[] = {"off", "steady", "breathe", "flicker", "stock_flicker"};
const int LED_BITS = 10, LED_MAX = (1 << LED_BITS) - 1;

static LedEffect effect = LED_OFF;
static int level = 80;

static void outPct(float pct) {
  static int last = -1;
  int duty = pct <= 0 ? 0 : max(1, (int)lroundf(LED_MAX * powf(min(pct, 100.0f) / 100.0f, 2.2f)));
  if (duty == last) return;
  last = duty;
  ledcWrite(PIN_EYE_L2, 0);
  ledcWrite(PIN_EYE_L1, duty);
}

void ledsBegin() {
  ledcAttach(PIN_EYE_L1, 20000, LED_BITS);
  ledcAttach(PIN_EYE_L2, 20000, LED_BITS);
  outPct(0);
}

bool ledEffectFromName(const char *name, LedEffect &out) {
  for (int i = 0; i <= LED_STOCK; i++) if (strcmp(name, LED_EFFECT_NAMES[i]) == 0) { out = (LedEffect)i; return true; }
  return false;
}

void ledsSet(LedEffect e, int lvl) { effect = e; level = constrain(lvl, 0, 100); }
LedEffect ledsEffect() { return effect; }
int ledsLevel() { return level; }

void ledsStep(uint32_t now) {
  static uint32_t nextFlip = 0;
  static bool on = false;
  switch (effect) {
    case LED_OFF: outPct(0); break;
    case LED_STEADY: outPct(level); break;
    case LED_BREATHE: outPct(level * (0.5f - 0.5f * cosf((now % 3000) * 2 * PI / 3000))); break;
    case LED_FLICKER:                     // a failing bulb: mostly on, random short drop-outs
      if ((int32_t)(now - nextFlip) >= 0) { on = !on; nextFlip = now + (on ? random(60, 900) : random(20, 120)); }
      outPct(on ? level : level * 0.15f);
      break;
    case LED_STOCK:                       // the stock show's rapid flicker
      if ((int32_t)(now - nextFlip) >= 0) { on = !on; nextFlip = now + (on ? random(20, 120) : random(20, 200)); }
      outPct(on ? level : 0);
      break;
  }
}
