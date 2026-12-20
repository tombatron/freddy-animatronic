/*
  freddy: the final controller firmware for the Freddy controller PCB (rev A and rev B)

  Milestone 1 (docs/firmware-plan.md): every part driven from a phone or PC, with safety,
  a JSON API over a WebSocket, and over-the-air updates. Shows, sound and voice come next.

  Board: ESP32S3 Dev Module. Tools menu:
    USB CDC On Boot: Enabled   Flash Size: 16MB   PSRAM: OPI PSRAM   Partition Scheme: Custom
    ("Custom" uses this sketch's partitions.csv: two 3 MB app slots for over-the-air updates,
    ~9.9 MB LittleFS for shows and clips.)
  Libraries: ESP Async WebServer and Async TCP (ESP32Async), ArduinoJson (7.x).
  WiFi: copy secrets.h.example to secrets.h. Without it Freddy starts an access point.

  Open http://freddy.local (it redirects to the IP). Settings PIN: 1987 until you change it.
  Updates after the first USB flash: Settings > Firmware update, or the Arduino IDE's
  network port "freddy" (password: the PIN).

  Serial: x or space = STOP, ? = version and address.

  Modules: settings, events (log and faults), shoulders, elbows, eyes, leds, inputs,
  safety, api (commands and state), web (WiFi, server, OTA), page.h (the web page).
*/

#include <WiFi.h>
#include "esp_task_wdt.h"
#include "config.h"
#include "settings.h"
#include "events.h"
#include "shoulders.h"
#include "elbows.h"
#include "eyes.h"
#include "leds.h"
#include "inputs.h"
#include "safety.h"
#include "web.h"
#include "show.h"
#include "audio.h"
#include "freddy_pcb_pins.h"

const char *FW_BUILD = __DATE__ " " __TIME__;

static void statusLed(uint32_t now) {
  // red: a fault; blue: something moving; green heartbeat: all good
  static uint32_t lastColor = 0xFFFFFFFF;
  bool moving = shoulderInfo(RIGHT).moving || shoulderInfo(LEFT).moving || strcmp(eyesInfo().phase, "idle") != 0;
  uint32_t c;
  if (hasFaults()) c = (now % 1000 < 500) ? 0x280000 : 0;
  else if (moving) c = 0x000028;
  else c = (now % 2000 < 80) ? 0x001400 : 0;
  if (c != lastColor) { lastColor = c; rgbLedWrite(PIN_STATUS_LED, c >> 16, (c >> 8) & 0xFF, c & 0xFF); }
}

// GPIO43 (the ESP32's TX pin) reads the right shoulder's top switch, so Serial must be the
// native USB port, not the UART on GPIO43/44.
#if !ARDUINO_USB_CDC_ON_BOOT
#error "Set Tools > USB CDC On Boot to Enabled (Serial must use the native USB port; GPIO43 is a switch input)"
#endif

void setup() {
  // Motors first, so every motor pin is driven to brake/off before anything else happens.
  shouldersBegin();
  eyesBegin();
  ledsBegin();
  elbowsBegin();
  inputsBegin();

  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);   // don't stall when no computer is listening
  for (uint32_t t0 = millis(); !Serial && millis() - t0 < 2000;) delay(10);
  settingsLoad();
  logf("freddy v%s (%s), reset reason %d", FW_VERSION, FW_BUILD, (int)esp_reset_reason());

  showsBegin();
  audioBegin();
  webBegin();

  // Watchdog: if loop() hangs, reset. A reset drops every motor pin.
  esp_task_wdt_config_t wdt = {.timeout_ms = 3000, .idle_core_mask = 0, .trigger_panic = true};
  if (esp_task_wdt_reconfigure(&wdt) != ESP_OK) esp_task_wdt_init(&wdt);
  esp_task_wdt_add(NULL);
}

void loop() {
  esp_task_wdt_reset();
  while (Serial.available()) {
    char k = Serial.read();
    if (k == 'x' || k == ' ') stopAll("serial");
    else if (k == '?') logf("freddy v%s (%s), http://%s", FW_VERSION, FW_BUILD,
                            (WiFi.status() == WL_CONNECTED ? WiFi.localIP() : WiFi.softAPIP()).toString().c_str());
  }
  uint32_t now = millis();
  inputsStep(now);
  shouldersStep(now);
  elbowsStep(now);
  eyesStep(now);
  ledsStep(now);
  safetyStep(now);
  showStep(now);
  webStep(now);
  statusLed(now);
}
