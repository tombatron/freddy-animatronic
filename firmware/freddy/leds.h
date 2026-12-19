// Eye LEDs on TB6612 B. Brightness is perceptual (gamma 2.2).
#pragma once
#include <Arduino.h>

enum LedEffect { LED_OFF, LED_STEADY, LED_BREATHE, LED_FLICKER, LED_STOCK };
extern const char *LED_EFFECT_NAMES[];

void ledsBegin();
void ledsStep(uint32_t now);
void ledsSet(LedEffect e, int level);     // level 0..100
bool ledEffectFromName(const char *name, LedEffect &out);
LedEffect ledsEffect();
int ledsLevel();
