#include "web.h"
#if __has_include("secrets.h")
#include "secrets.h"                       // before config.h, so its AP_PASS wins
#define HAVE_WIFI_SECRETS 1
#endif
#include <WiFi.h>
#include <ESPmDNS.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoOTA.h>
#include <Update.h>
#include "config.h"
#include "settings.h"
#include "events.h"
#include "api.h"
#include "safety.h"
#include "page.h"
#include "show.h"
#include "audio.h"
#include "espeak_bundle.h"
#include <LittleFS.h>

static AsyncWebServer server(80);
static AsyncWebSocket ws("/api");

// WebSocket callbacks run in the network task: hand messages to loop() through a queue.
struct Msg { uint32_t client; char text[384]; };
static QueueHandle_t inbox;

// Which connections entered the PIN.
const int MAX_CLIENTS = 8;
static struct { uint32_t id; bool unlocked; } unlockTab[MAX_CLIENTS];
static bool &unlockedFor(uint32_t id) {
  for (auto &u : unlockTab) if (u.id == id) return u.unlocked;
  for (auto &u : unlockTab) if (u.id == 0) { u.id = id; u.unlocked = false; return u.unlocked; }
  unlockTab[0] = {id, false};                // full: recycle (the old one just has to re-enter the PIN)
  return unlockTab[0].unlocked;
}
static void forget(uint32_t id) { for (auto &u : unlockTab) if (u.id == id) u = {0, false}; }

static bool staMode = false, apMode = false;
static volatile bool rebootAt = false;
static uint32_t rebootTime = 0;
static String lastState;
static uint32_t lastLogSent = 0;
static volatile bool newClient = false;
static volatile uint32_t streamClient = 0;   // who last sent stream audio

bool netUp() { return (staMode && WiFi.status() == WL_CONNECTED) || apMode; }

static String myIp() { return staMode ? WiFi.localIP().toString() : WiFi.softAPIP().toString(); }

static void onWs(AsyncWebSocket *, AsyncWebSocketClient *c, AwsEventType type, void *arg, uint8_t *data, size_t len) {
  if (type == WS_EVT_CONNECT) { newClient = true; return; }
  if (type == WS_EVT_DISCONNECT) {
    forget(c->id());
    if (c->id() == streamClient) { streamClient = 0; audioStreamEnd(); }   // the sender went away
    return;
  }
  if (type != WS_EVT_DATA) return;
  AwsFrameInfo *info = (AwsFrameInfo *)arg;
  if (info->opcode == WS_BINARY) { streamClient = c->id(); audioStreamData(data, len); return; }   // stream audio (any piece of any frame)
  if (!info->final || info->index != 0 || info->len != len || info->opcode != WS_TEXT) return;   // whole text frames only (for now)
  Msg m; m.client = c->id();
  size_t n = min(len, sizeof m.text - 1);
  memcpy(m.text, data, n); m.text[n] = 0;
  if (xQueueSend(inbox, &m, 0) != pdTRUE) c->text("{\"evt\":\"error\",\"msg\":\"busy\"}");
}

static bool pinOk(AsyncWebServerRequest *r) {
  if (r->hasHeader("X-PIN") && r->header("X-PIN") == S.pin) return true;
  return r->hasParam("pin") && r->getParam("pin")->value() == S.pin;
}

static void setupServer() {
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *r) {
    // Reached as freddy.local (any .local name)? Send the browser to the IP: .local lookups
    // stall at random and make the controls lag. Any other host (the IP, or an HTTPS name
    // through a proxy) is served as is.
    String host = r->host();
    int colon = host.indexOf(':');
    String bare = colon >= 0 ? host.substring(0, colon) : host;
    bare.toLowerCase();
    if (bare.endsWith(".local")) { r->redirect(("http://" + myIp() + "/").c_str()); return; }
    AsyncWebServerResponse *res = r->beginResponse(200, "text/html", (const uint8_t *)PAGE_HTML, strlen(PAGE_HTML));
    res->addHeader("Cache-Control", "no-store");
    r->send(res);
  });

  // Firmware update: POST the .bin with the PIN in an X-PIN header.
  server.on("/update", HTTP_POST,
    [](AsyncWebServerRequest *r) {
      if (!pinOk(r)) { r->send(403, "text/plain", "wrong PIN"); return; }
      bool good = !Update.hasError();
      r->send(good ? 200 : 500, "text/plain", good ? "updated, restarting" : Update.errorString());
      if (good) { rebootTime = millis() + 800; rebootAt = true; }
    },
    [](AsyncWebServerRequest *r, const String &, size_t index, uint8_t *data, size_t len, bool final) {
      if (!pinOk(r)) return;
      if (index == 0) {
        stopAll("firmware update");
        logf("firmware update: receiving");
        if (!Update.begin(UPDATE_SIZE_UNKNOWN)) { logf("update: %s", Update.errorString()); return; }
      }
      if (Update.isRunning() && Update.write(data, len) != len) logf("update: %s", Update.errorString());
      if (final && Update.isRunning()) {
        if (Update.end(true)) logf("firmware update: %u bytes, OK", (unsigned)(index + len));
        else logf("update: %s", Update.errorString());
      }
    });

  // Shows: GET /shows (list), GET /show?name=x, POST /show?name=x (body: the JSON), DELETE /show?name=x
  server.on("/shows", HTTP_GET, [](AsyncWebServerRequest *r) {
    r->send(200, "application/json", showsListJson());
  });
  server.on("/show", HTTP_GET, [](AsyncWebServerRequest *r) {
    String body;
    if (!r->hasParam("name") || !showRead(r->getParam("name")->value().c_str(), body)) { r->send(404, "text/plain", "no such show"); return; }
    r->send(200, "application/json", body);
  });
  server.on("/show", HTTP_DELETE, [](AsyncWebServerRequest *r) {
    bool ok = r->hasParam("name") && showDelete(r->getParam("name")->value().c_str());
    r->send(ok ? 200 : 404, "text/plain", ok ? "deleted" : "no such show (or it's playing)");
  });
  server.on("/show", HTTP_POST,
    [](AsyncWebServerRequest *r) {
      char *buf = (char *)r->_tempObject;
      size_t len = buf ? strlen(buf) : 0;
      String err;
      if (!r->hasParam("name")) { r->send(400, "text/plain", "name missing"); return; }
      if (!buf) { r->send(400, "text/plain", "empty body, or too big (max 32 KB)"); return; }
      if (showSave(r->getParam("name")->value().c_str(), buf, len, err)) r->send(200, "text/plain", "saved");
      else r->send(400, "text/plain", err);
    },
    nullptr,
    [](AsyncWebServerRequest *r, uint8_t *data, size_t len, size_t index, size_t total) {
      if (total > 32 * 1024) return;                 // the handler above reports it
      if (index == 0) { r->_tempObject = calloc(total + 1, 1); }   // freed by the server
      if (r->_tempObject && index + len <= total) memcpy((char *)r->_tempObject + index, data, len);
    });

  // eSpeak-NG for the page's type-to-speak (English only, gzipped, built into the firmware).
  // Revalidated by ETag, so a firmware update with a new bundle is picked up.
  auto bundle = [](const char *type, const uint8_t *gz, size_t len) {
    return [type, gz, len](AsyncWebServerRequest *r) {
      if (r->hasHeader("If-None-Match") && r->header("If-None-Match") == "\"" ESPEAK_TAG "\"") { r->send(304); return; }
      AsyncWebServerResponse *res = r->beginResponse(200, type, gz, len);
      res->addHeader("Content-Encoding", "gzip");
      res->addHeader("Cache-Control", "no-cache");
      res->addHeader("ETag", "\"" ESPEAK_TAG "\"");
      r->send(res);
    };
  };
  server.on("/espeak-ng.js", HTTP_GET, bundle("text/javascript", ESPEAK_JS_GZ, sizeof ESPEAK_JS_GZ));
  server.on("/espeak-ng.data", HTTP_GET, bundle("application/octet-stream", ESPEAK_DATA_GZ, sizeof ESPEAK_DATA_GZ));

  // Sound clips: GET /clips (list + free space), GET /clip?name=x (the WAV), POST /clip?name=x
  // (body: a 16-bit PCM WAV; the page converts anything the browser can decode), DELETE /clip?name=x
  server.on("/clips", HTTP_GET, [](AsyncWebServerRequest *r) { r->send(200, "application/json", clipsListJson()); });
  server.on("/clip", HTTP_GET, [](AsyncWebServerRequest *r) {
    String path = r->hasParam("name") ? clipPath(r->getParam("name")->value().c_str()) : "";
    if (!path.length() || !LittleFS.exists(path)) { r->send(404, "text/plain", "no such clip"); return; }
    r->send(LittleFS, path, "audio/wav");
  });
  server.on("/clip", HTTP_DELETE, [](AsyncWebServerRequest *r) {
    bool ok = r->hasParam("name") && clipDelete(r->getParam("name")->value().c_str());
    r->send(ok ? 200 : 404, "text/plain", ok ? "deleted" : "no such clip");
  });
  server.on("/clip", HTTP_POST,
    [](AsyncWebServerRequest *r) {
      if (r->_tempObject) { r->send(400, "text/plain", (const char *)r->_tempObject); return; }   // the start failed (freed by the server)
      String err;
      if (clipUploadEnd(err)) r->send(200, "text/plain", "saved");
      else r->send(400, "text/plain", err);
    },
    nullptr,
    [](AsyncWebServerRequest *r, uint8_t *data, size_t len, size_t index, size_t total) {
      if (index == 0) {
        String err;
        if (!r->hasParam("name")) err = "name missing";
        else if (!clipUploadBegin(r->getParam("name")->value().c_str(), total, err)) {}
        if (err.length()) { r->_tempObject = strdup(err.c_str()); return; }
      }
      if (!r->_tempObject) clipUploadWrite(data, len);
    });

  ws.onEvent(onWs);
  server.addHandler(&ws);
  server.onNotFound([](AsyncWebServerRequest *r) { r->send(404, "text/plain", "not found"); });
  server.begin();
}

static void setupWifi() {
  WiFi.setHostname(HOSTNAME);
#ifdef HAVE_WIFI_SECRETS
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.printf("# joining WiFi \"%s\"", WIFI_SSID);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) { delay(250); Serial.print("."); }
  Serial.println();
  staMode = WiFi.status() == WL_CONNECTED;
#endif
  if (staMode) {
    WiFi.setSleep(false);
    logf("WiFi: http://%s.local or http://%s", HOSTNAME, myIp().c_str());
  } else {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);
    apMode = true;
    logf("access point \"%s\" (password %s): http://%s", AP_SSID, AP_PASS, myIp().c_str());
  }
  if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);
}

static void setupOta() {
  // Upload from the Arduino IDE over WiFi (Tools > Port > freddy). Password: the PIN.
  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.setPassword(S.pin);
  ArduinoOTA.setMdnsEnabled(false);        // mDNS is already running; the service is added below
  ArduinoOTA.onStart([]() { stopAll("firmware update"); });
  ArduinoOTA.begin();
  MDNS.enableArduino(3232, true);
}

void webBegin() {
  inbox = xQueueCreate(8, sizeof(Msg));
  setupWifi();
  setupServer();
  setupOta();
}

static void pushLog(uint32_t client) {
  LogLine lines[LOG_LINES];
  int n = logSince(client ? 0 : lastLogSent, lines, LOG_LINES);
  if (!n) return;
  String s = "{\"evt\":\"log\",\"lines\":[";
  for (int i = 0; i < n; i++) {
    if (i) s += ',';
    s += "{\"seq\":"; s += lines[i].seq; s += ",\"ms\":"; s += lines[i].ms;
    s += ",\"fault\":"; s += lines[i].fault ? "true" : "false"; s += ",\"text\":\"";
    for (const char *p = lines[i].text; *p; p++) { if (*p == '"' || *p == '\\') s += '\\'; s += *p; }
    s += "\"}";
  }
  s += "]}";
  if (client) ws.text(client, s);
  else { ws.textAll(s); lastLogSent = lines[n - 1].seq; }
}

void webStep(uint32_t now) {
  ArduinoOTA.handle();

  Msg m;
  while (xQueueReceive(inbox, &m, 0) == pdTRUE) {
    String r = apiCommand(m.text, unlockedFor(m.client));
    ws.text(m.client, r);
  }

  // State: built every 100 ms, sent only when it changed (or to a new connection).
  static uint32_t lastBuild = 0;
  if (now - lastBuild >= 100 && ws.count() > 0) {
    lastBuild = now;
    String s = apiState();
    bool force = newClient;
    if ((s != lastState || force) && ws.availableForWriteAll()) {
      ws.textAll(s);
      lastState = s;
      if (force) { newClient = false; lastLogSent = 0; }   // a new page gets the whole log
    }
    if (logSeq() != lastLogSent) pushLog(0);
  }

  static uint32_t lastClean = 0;
  if (now - lastClean >= 1000) { lastClean = now; ws.cleanupClients(); }

  if (rebootAt && (int32_t)(now - rebootTime) >= 0) ESP.restart();
}
