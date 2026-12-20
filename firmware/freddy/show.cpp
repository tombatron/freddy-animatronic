#include "show.h"
#include <LittleFS.h>
#include <ArduinoJson.h>
#include "config.h"
#include "events.h"
#include "api.h"
#include "safety.h"
#include "shoulders.h"
#include "eyes.h"
#include "leds.h"
#include "audio.h"
#include "elbows.h"

const size_t MAX_SHOW_BYTES = 32 * 1024;
const int MAX_STEPS = 600;
const float END_GRACE_S = 15;         // after the last step, wait at most this long for moves to finish

static const char *KNOWN[] = {"shoulder", "elbow", "eyes", "leds", "home", "sound", "say"};

static bool fsOk = false;
static JsonDocument doc;              // the running show
static int order[MAX_STEPS], nSteps = 0, next = 0;
static bool running = false, rest = true, skippedAudio = false, faultsAtStart = false;
static bool preparing = false;        // getting into the starting position before the clock starts
static uint32_t prepAt = 0, prepMinMs = 0;
static float from_ = 0;
static char name_[25] = "";
static uint32_t startAt = 0;
static float length_ = 0, lastStepT = 0, movesEndT = 0;
static LedEffect ledsBefore; static int levelBefore;

static String pathFor(const char *name) { return String("/shows/") + name + ".json"; }

bool showNameOk(const char *n) {
  size_t len = strlen(n);
  if (len < 1 || len > 24) return false;
  for (const char *p = n; *p; p++)
    if (!(islower(*p) || isdigit(*p) || *p == '_' || *p == '-')) return false;
  return true;
}

static bool knownDo(const char *d) {
  for (auto k : KNOWN) if (!strcmp(d, k)) return true;
  return false;
}

// Checks the shape; the commands themselves are checked as they run (errors go to the log).
static bool validate(JsonDocument &d, String &err) {
  JsonArrayConst steps = d["steps"];
  if (steps.isNull()) { err = "needs a \"steps\" list"; return false; }
  if (steps.size() == 0) { err = "\"steps\" is empty"; return false; }
  if ((int)steps.size() > MAX_STEPS) { err = "too many steps (max " + String(MAX_STEPS) + ")"; return false; }
  if (!d["length"].isNull() && !(d["length"].is<float>() && d["length"].as<float>() > 0)) { err = "\"length\" must be seconds > 0"; return false; }
  int i = 0;
  for (JsonObjectConst s : steps) {
    i++;
    if (s.isNull()) { err = "step " + String(i) + " isn't an object"; return false; }
    if (!s["t"].is<float>() || s["t"].as<float>() < 0) { err = "step " + String(i) + ": \"t\" must be seconds >= 0"; return false; }
    const char *d2 = s["do"] | "";
    if (!knownDo(d2)) { err = "step " + String(i) + ": unknown \"do\": \"" + String(d2) + "\""; return false; }
    if (!strcmp(d2, "sound") && !s["clip"].is<const char *>() && !(s["stop"] | false)) { err = "step " + String(i) + ": sound needs \"clip\""; return false; }
    if (!strcmp(d2, "say") && !s["text"].is<const char *>()) { err = "step " + String(i) + ": say needs \"text\""; return false; }
  }
  return true;
}

static const char *DEMO = R"json({
  "name": "Demo wave",
  "steps": [
    {"t": 0.0, "do": "leds", "effect": "steady", "level": 80},
    {"t": 0.0, "do": "eyes", "sweep": true},
    {"t": 0.2, "do": "shoulder", "side": "R", "to": "up"},
    {"t": 1.0, "do": "elbow", "side": "R", "pos": 200, "ms": 1000},
    {"t": 2.0, "do": "elbow", "side": "L", "pos": -200, "ms": 600},
    {"t": 2.8, "do": "elbow", "side": "L", "pos": -600, "ms": 600},
    {"t": 3.6, "do": "elbow", "side": "L", "pos": -200, "ms": 600},
    {"t": 4.4, "do": "elbow", "side": "L", "pos": -600, "ms": 600},
    {"t": 5.5, "do": "leds", "effect": "flicker"},
    {"t": 7.0, "do": "elbow", "side": "R", "pos": -700, "ms": 1200},
    {"t": 7.5, "do": "shoulder", "side": "R", "to": "down"}
  ]
})json";

void showsBegin() {
  fsOk = LittleFS.begin(true);         // formats on first use
  if (!fsOk) { logf("storage: LittleFS failed to mount; shows unavailable"); return; }
  if (!LittleFS.exists("/shows")) LittleFS.mkdir("/shows");
  File dir = LittleFS.open("/shows");
  bool any = false;
  for (File f = dir.openNextFile(); f; f = dir.openNextFile()) if (String(f.name()).endsWith(".json")) { any = true; break; }
  if (!any) { File f = LittleFS.open("/shows/demo.json", "w"); if (f) { f.print(DEMO); f.close(); } }
}

String showsListJson() {
  JsonDocument out; JsonArray a = out.to<JsonArray>();
  if (fsOk) {
    File dir = LittleFS.open("/shows");
    for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
      String fn = f.name();
      if (!fn.endsWith(".json")) continue;
      JsonDocument filter; filter["name"] = true; filter["length"] = true; filter["steps"][0]["t"] = true;
      JsonDocument d;
      deserializeJson(d, f, DeserializationOption::Filter(filter));
      JsonObject o = a.add<JsonObject>();
      o["name"] = fn.substring(0, fn.length() - 5);
      o["title"] = d["name"] | o["name"].as<const char *>();
      float last = 0;
      for (JsonObjectConst s : d["steps"].as<JsonArrayConst>()) last = max(last, s["t"].as<float>());
      o["length"] = d["length"] | last;
      o["steps"] = d["steps"].size();
    }
  }
  String s; serializeJson(out, s);
  return s;
}

bool showRead(const char *name, String &out) {
  if (!fsOk || !showNameOk(name)) return false;
  File f = LittleFS.open(pathFor(name), "r");
  if (!f) return false;
  out = f.readString();
  return true;
}

bool showSave(const char *name, const char *json, size_t len, String &err) {
  if (!fsOk) { err = "storage unavailable"; return false; }
  if (!showNameOk(name)) { err = "file name: 1-24 of a-z 0-9 _ -"; return false; }
  if (len > MAX_SHOW_BYTES) { err = "too big (max 32 KB)"; return false; }
  JsonDocument d;
  DeserializationError e = deserializeJson(d, json, len);
  if (e) { err = String("not valid JSON: ") + e.c_str(); return false; }
  if (!validate(d, err)) return false;
  if (running && !strcmp(name, name_)) { err = "that show is playing; stop it first"; return false; }
  File f = LittleFS.open(pathFor(name), "w");
  if (!f) { err = "couldn't write the file"; return false; }
  f.write((const uint8_t *)json, len);
  f.close();
  logf("show \"%s\" saved (%u steps)", name, (unsigned)d["steps"].size());
  return true;
}

bool showDelete(const char *name) {
  if (!fsOk || !showNameOk(name) || (running && !strcmp(name, name_))) return false;
  bool ok = LittleFS.remove(pathFor(name));
  if (ok) logf("show \"%s\" deleted", name);
  return ok;
}

// A step as an API command: "do" becomes "cmd"; "t" and the say-only fields are dropped.
static String runStep(JsonObject s, int elbowMs = 0) {
  const char *what = s["do"] | "";
  if (!strcmp(what, "say")) what = "sound";
  JsonDocument c;
  for (JsonPair p : s) {
    const char *k = p.key().c_str();
    if (strcmp(k, "t") && strcmp(k, "do") && strcmp(k, "text") && strcmp(k, "voice") && strcmp(k, "speaker") && strcmp(k, "speed")) c[k] = p.value();
  }
  c["cmd"] = what;
  if (elbowMs) c["ms"] = elbowMs;
  return apiShowCommand(c.as<JsonObjectConst>());
}

bool showPlay(const char *name, String &err, float from) {
  if (running) { err = "a show is already playing"; return false; }
  if (!bootDone()) { err = "still starting up"; return false; }
  if (!showNameOk(name)) { err = "bad show name"; return false; }
  File f = fsOk ? LittleFS.open(pathFor(name), "r") : File();
  if (!f) { err = "no such show"; return false; }
  doc.clear();
  DeserializationError e = deserializeJson(doc, f);
  f.close();
  if (e) { err = String("show file isn't valid JSON: ") + e.c_str(); return false; }
  if (!validate(doc, err)) return false;

  // Run order: by time, keeping file order for equal times.
  JsonArray steps = doc["steps"];
  nSteps = steps.size();
  for (int i = 0; i < nSteps; i++) order[i] = i;
  std::stable_sort(order, order + nSteps, [&](int a, int b) { return steps[a]["t"].as<float>() < steps[b]["t"].as<float>(); });
  lastStepT = steps[order[nSteps - 1]]["t"];
  movesEndT = lastStepT;
  length_ = doc["length"] | 0.0f;
  rest = doc["rest"] | true;
  next = 0; skippedAudio = false;
  strlcpy(name_, name, sizeof name_);
  ledsBefore = ledsEffect(); levelBefore = ledsLevel();
  faultsAtStart = hasFaults();

  // Get into the starting position first: home everything, then (when starting part way in) put
  // each part where the steps before that point leave it. Sounds before that point are skipped.
  from_ = max(0.0f, from);
  int elR = elbowPos(RIGHT), elL = elbowPos(LEFT);
  homeAll();
  enum { SH_R, SH_L, EL_R, EL_L, EYES, LEDS, N_PARTS };
  int last[N_PARTS]; for (int &x : last) x = -1;
  for (; next < nSteps && steps[order[next]]["t"].as<float>() < from_; next++) {
    JsonObject st = steps[order[next]];
    const char *d = st["do"] | "", *side = st["side"] | "R";
    if (!strcmp(d, "home")) { for (int &x : last) if (x != LEDS) x = -1; continue; }
    if (!strcmp(d, "shoulder")) {
      if (strcmp(side, "L")) last[SH_R] = order[next];
      if (strcmp(side, "R")) last[SH_L] = order[next];
    } else if (!strcmp(d, "elbow")) last[strcmp(side, "L") ? EL_R : EL_L] = order[next];
    else if (!strcmp(d, "eyes")) last[EYES] = order[next];
    else if (!strcmp(d, "leds")) last[LEDS] = order[next];
  }
  for (int part = 0; part < N_PARTS; part++) {
    if (last[part] < 0) continue;
    JsonObject st = steps[last[part]];
    if (part == SH_R || part == SH_L) {            // just that side, even if the step was "both"
      shoulderTo(part == SH_R ? RIGHT : LEFT, !strcmp(st["to"] | "", "up") ? 1.0f : st["to"].is<float>() ? st["to"].as<float>() : 0.0f);
      continue;
    }
    String r = runStep(st, (part == EL_R || part == EL_L) ? 800 : 0);
    if (r.length()) logf("show: getting ready: %s", r.c_str());
  }
  // Wait at least long enough for the elbows (which don't report when they arrive) if they move.
  prepMinMs = (elbowPos(RIGHT) != elR || elbowPos(LEFT) != elL) ? 1600 : 300;
  prepAt = millis();
  preparing = true;
  running = true;
  if (from_ > 0) logf("show \"%s\": getting ready to start at %.1f s", name_, from_);
  else logf("show \"%s\": getting ready", name_);
  return true;
}

static void finish(const char *how) {
  running = false;
  logf("show \"%s\" %s", name_, how);
  audioStop();
  if (rest) { homeAll(); ledsSet(ledsBefore, levelBefore); }
  name_[0] = 0;
}

void showStop(const char *why) {
  if (!running) return;
  running = false;
  ledsSet(ledsBefore, levelBefore);    // the eye lights go back to how they were before the show
  audioStop();
  logf("show \"%s\" stopped (%s)", name_, why);
  name_[0] = 0;
}

bool showRunning() { return running; }
bool showPreparing() { return running && preparing; }
const char *showName() { return name_; }
float showElapsed() { return !running ? 0 : preparing ? from_ : (millis() - startAt) / 1000.0f; }
float showLength() { return length_ > 0 ? length_ : max(movesEndT, lastStepT); }

void showStep(uint32_t now) {
  if (!running) return;
  if (!faultsAtStart && hasFaults()) { stopAll("fault during the show"); return; }
  if (preparing) {
    bool moving = shoulderInfo(RIGHT).moving || shoulderInfo(LEFT).moving || strcmp(eyesInfo().phase, "seeking") == 0;
    uint32_t waited = now - prepAt;
    if ((moving || waited < prepMinMs) && waited < 15000) return;
    preparing = false;
    startAt = now - (uint32_t)(from_ * 1000);
    logf("show \"%s\" playing", name_);
  }
  float t = (now - startAt) / 1000.0f;
  JsonArray steps = doc["steps"];
  while (next < nSteps && steps[order[next]]["t"].as<float>() <= t) {
    JsonObject s = steps[order[next]];
    int idx = order[next] + 1;
    next++;
    const char *what = s["do"] | "";
    if (!strcmp(what, "say")) {         // rendered to a clip by the page when the show was saved
      if (!s["clip"].is<const char *>()) {
        if (!skippedAudio) { skippedAudio = true; logf("show: a \"say\" step has no clip (save the show from the Shows tab to make it)"); }
        continue;
      }
      what = "sound";
    }
    if ((!strcmp(what, "sound") || !strcmp(s["do"] | "", "say")) && s["clip"].is<const char *>())
      movesEndT = max(movesEndT, s["t"].as<float>() + audioClipSeconds(s["clip"]));
    if (!strcmp(what, "elbow")) movesEndT = max(movesEndT, s["t"].as<float>() + (s["ms"] | 1500) / 1000.0f);
    String r = runStep(s);
    if (r.length()) logf("show step %d (%s at %.1f s): %s", idx, what, s["t"].as<float>(), r.c_str());
    if (!running) return;              // the step stopped the show (e.g. a fault)
  }
  if (next < nSteps) return;
  if (length_ > 0) { if (t >= length_) finish("finished"); return; }
  // No length given: end once every move from the last steps is done.
  bool moving = shoulderInfo(RIGHT).moving || shoulderInfo(LEFT).moving || strcmp(eyesInfo().phase, "seeking") == 0 || audioNow()[0];
  if (t >= movesEndT && (!moving || t >= lastStepT + END_GRACE_S)) finish("finished");
}
