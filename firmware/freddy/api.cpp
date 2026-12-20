#include "api.h"
#include <ArduinoJson.h>
#include <WiFi.h>
#include "config.h"
#include "settings.h"
#include "events.h"
#include "shoulders.h"
#include "elbows.h"
#include "eyes.h"
#include "leds.h"
#include "inputs.h"
#include "safety.h"
#include "show.h"
#include "audio.h"

static String reply(JsonVariantConst id, const char *evt, const char *msg = nullptr) {
  JsonDocument d;
  d["evt"] = evt;
  if (!id.isNull()) d["id"] = id;
  if (msg) d["msg"] = msg;
  String s; serializeJson(d, s);
  return s;
}

// "L", "left", "R", "right", "both" -> bit mask (1 = right, 2 = left)
static int sides(const char *s) {
  if (!s) return 0;
  if (!strcasecmp(s, "both")) return 3;
  if (s[0] == 'L' || s[0] == 'l') return 2;
  if (s[0] == 'R' || s[0] == 'r') return 1;
  return 0;
}

static bool isMotion(const char *c) {
  static const char *M[] = {"home", "shoulder", "elbow", "eyes", "leds", "sound", "stream", "arm_calibrate", "eyes_calibrate"};
  for (auto m : M) if (!strcmp(c, m)) return true;
  return false;
}

// One command. fromShow: a show step (only motion commands; doesn't stop the show).
static String run(JsonObjectConst d, bool &unlocked, bool fromShow) {
  JsonVariantConst id = d["id"];
  const char *cmd = d["cmd"] | "";
  auto ok = [&](const char *m = nullptr) { return reply(id, "ack", m); };
  auto err = [&](const char *m) { return reply(id, "error", m); };

  if (fromShow) {
    static const char *SHOW_OK[] = {"home", "shoulder", "elbow", "eyes", "leds", "sound"};
    bool allowed = false;
    for (auto c : SHOW_OK) if (!strcmp(cmd, c)) allowed = true;
    if (!allowed) return err("not allowed in a show");
  } else if (showRunning() && isMotion(cmd)) {
    stopAll("manual control");       // the page always wins: end the show and everything it started
  }

  if (!strcmp(cmd, "stop")) { stopAll("command"); return ok(); }
  if (!strcmp(cmd, "show")) {
    const char *n = d["name"] | "";
    String e;
    if (!showPlay(n, e, d["from"] | 0.0f)) return err(e.c_str());
    return ok();
  }
  if (!strcmp(cmd, "home")) { homeAll(); return ok(); }
  if (!strcmp(cmd, "clear_faults")) { clearFaults(); return ok(); }

  if (!strcmp(cmd, "shoulder")) {
    int m = sides(d["side"]);
    if (!m) return err("side must be L, R or both");
    JsonVariantConst to = d["to"];
    for (int s = 0; s < 2; s++) {
      if (!(m & (1 << s))) continue;
      if (to.is<float>()) shoulderTo(s, to.as<float>());
      else {
        const char *t = to | "";
        if (!strcmp(t, "up")) shoulderTo(s, 1);
        else if (!strcmp(t, "down")) shoulderTo(s, 0);
        else if (!strcmp(t, "home")) shoulderHome(s);
        else if (!strcmp(t, "stop")) shoulderStop(s);
        else return err("to must be up, down, home, stop or 0..1");
      }
    }
    return ok();
  }

  if (!strcmp(cmd, "elbow")) {
    int m = sides(d["side"]);
    if (!m) return err("side must be L, R or both");
    if (!d["pos"].is<int>()) return err("pos missing");
    int pos = d["pos"], ms = d["ms"] | 0;
    for (int s = 0; s < 2; s++) {
      if (!(m & (1 << s))) continue;
      int t = ms > 0 ? ms : constrain(abs(pos - elbowPos(s)) * 16 / 10, 400, 2000);   // ~1.6 ms per unit
      elbowTo(s, pos, t);
    }
    return ok();
  }

  if (!strcmp(cmd, "eyes")) {
    if (d["sweep"].is<bool>()) { eyesSweep(d["sweep"]); return ok(); }
    if (d["to"].is<float>()) { eyesTo(d["to"]); return ok(); }
    return err("eyes needs to or sweep");
  }

  if (!strcmp(cmd, "leds")) {
    LedEffect e = ledsEffect();
    if (d["effect"].is<const char *>() && !ledEffectFromName(d["effect"], e)) return err("unknown effect");
    ledsSet(e, d["level"] | ledsLevel());
    return ok();
  }

  if (!strcmp(cmd, "sound")) {
    if (d["stop"] | false) { audioStop(); return ok(); }
    const char *c = d["clip"] | "";
    String e;
    if (!audioPlay(c, e)) return err(e.c_str());
    return ok();
  }
  if (!strcmp(cmd, "volume")) {
    if (!d["level"].is<float>()) return err("level missing");
    settingSet("volume", d["level"]);
    return ok();
  }
  if (!strcmp(cmd, "stream")) {
    String e;
    if (!audioStreamStart(d["rate"] | 16000, d["buffer_ms"] | 300, e)) return err(e.c_str());
    return ok("streaming");
  }
  if (!strcmp(cmd, "stream_end")) { audioStreamEnd(); return ok(); }

  if (!strcmp(cmd, "unlock")) {
    const char *p = d["pin"] | "";
    unlocked = strcmp(p, S.pin) == 0;
    return unlocked ? ok("unlocked") : err("wrong PIN");
  }

  // ---- settings (PIN) ----
  bool settingsCmd = !strcmp(cmd, "settings") || !strcmp(cmd, "set") || !strcmp(cmd, "settings_reset") ||
                     !strcmp(cmd, "pin") || !strcmp(cmd, "eyes_calibrate") || !strcmp(cmd, "eyes_swap") ||
                     !strcmp(cmd, "arm_calibrate");
  if (settingsCmd && !unlocked) return err("locked: enter the PIN");
  if (!strcmp(cmd, "settings")) return apiSettings();
  if (!strcmp(cmd, "set")) {
    const char *k = d["key"] | "";
    if (!d["value"].is<float>()) return err("value missing");
    if (!settingSet(k, d["value"])) return err("unknown setting");
    logf("setting %s = %g", k, d["value"].as<float>());
    return ok();
  }
  if (!strcmp(cmd, "settings_reset")) { settingsReset(); logf("settings reset to defaults"); return ok(); }
  if (!strcmp(cmd, "pin")) {
    const char *n = d["new"] | "";
    size_t len = strlen(n);
    if (len < 4 || len > 8) return err("PIN must be 4 to 8 characters");
    strlcpy(S.pin, n, sizeof S.pin);
    settingsSave();
    logf("PIN changed");
    return ok();
  }
  if (!strcmp(cmd, "eyes_calibrate")) { eyesCalibrate(); return ok(); }
  if (!strcmp(cmd, "eyes_swap")) { eyesSwap(); return ok(); }
  if (!strcmp(cmd, "arm_calibrate")) {
    int m = sides(d["side"]);
    if (m != 1 && m != 2) return err("side must be L or R");
    shoulderCalibrate(m == 2 ? LEFT : RIGHT);
    return ok();
  }

  return err("unknown command");
}

String apiCommand(const char *json, bool &unlocked) {
  JsonDocument d;
  if (deserializeJson(d, json)) return reply(JsonVariantConst(), "error", "not JSON");
  return run(d.as<JsonObjectConst>(), unlocked, false);
}

String apiShowCommand(JsonObjectConst c) {
  bool unlocked = false;
  String r = run(c, unlocked, true);
  JsonDocument d;
  if (deserializeJson(d, r) || strcmp(d["evt"] | "", "error")) return "";
  return d["msg"] | "error";
}

static float q(float v, float step) { return roundf(v / step) * step; }

String apiState() {
  JsonDocument d;
  d["evt"] = "state";
  d["ver"] = FW_VERSION;
  d["booted"] = bootDone();
  JsonObject au = d["audio"].to<JsonObject>();
  au["now"] = audioNow();
  au["vol"] = (int)S.volume;
  if (showRunning()) {
    JsonObject sh = d["show"].to<JsonObject>();
    sh["name"] = showName();
    sh["t"] = q(showElapsed(), 0.5f);
    sh["len"] = q(showLength(), 0.5f);
    sh["prep"] = showPreparing();
  } else d["show"] = nullptr;
  d["vmot"] = q(vmot(), 0.1f);
  bool sta = WiFi.status() == WL_CONNECTED;
  d["ip"] = sta ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
  d["rssi"] = sta ? (int)q(WiFi.RSSI(), 5) : 0;
  for (int s = 0; s < 2; s++) {
    ShoulderInfo i = shoulderInfo(s);
    JsonObject o = d["shoulders"][s == LEFT ? "L" : "R"].to<JsonObject>();
    o["pos"] = q(i.pos, 0.02f);
    o["homed"] = i.homed;
    o["phase"] = i.phase;
    o["amps"] = q(i.amps, 0.05f);
    o["peak"] = q(i.peak, 0.05f);
    if (i.sw) { o["swHome"] = i.atHome; o["swTop"] = i.atTop; }
    JsonObject e = d["elbows"][s == LEFT ? "L" : "R"].to<JsonObject>();
    e["pos"] = elbowPos(s);
    e["min"] = elbowMin(s);
    e["max"] = elbowMax(s);
  }
  EyeInfo ei = eyesInfo();
  JsonObject e = d["eyes"].to<JsonObject>();
  e["sensor"] = ei.sensor;
  e["magnet"] = ei.magnet;
  e["cal"] = ei.calibrated;
  e["pct"] = (int)q(ei.pct, 5);
  e["angle"] = q(ei.angle, 0.5f);
  e["phase"] = ei.phase;
  JsonObject l = d["leds"].to<JsonObject>();
  l["effect"] = LED_EFFECT_NAMES[ledsEffect()];
  l["level"] = ledsLevel();
  JsonObject in = d["inputs"].to<JsonObject>();
  in["pir"] = pirMotion();
  in["pirMv"] = (int)q(pirMv(), 50);
  in["trig"] = triggerPressed();
  d["faults"] = serialized(faultsJson());
  String s; serializeJson(d, s);
  return s;
}

String apiSettings() {
  JsonDocument d;
  d["evt"] = "settings";
  JsonArray a = d["defs"].to<JsonArray>();
  for (int i = 0; i < SETTING_COUNT; i++) {
    const SettingDef &sd = SETTING_DEFS[i];
    JsonObject o = a.add<JsonObject>();
    o["key"] = sd.key; o["label"] = sd.label; o["group"] = sd.group;
    o["value"] = *sd.ptr; o["min"] = sd.min; o["max"] = sd.max; o["step"] = sd.step;
  }
  String s; serializeJson(d, s);
  return s;
}
