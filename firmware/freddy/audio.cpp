#include "audio.h"
#include <ESP_I2S.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <freertos/stream_buffer.h>
#include "config.h"
#include "settings.h"
#include "events.h"
#include "freddy_pcb_pins.h"

const size_t STREAM_BUF = 256 * 1024;     // in PSRAM; the jitter buffer fills to buffer_ms of it
const uint32_t STREAM_IDLE_MS = 1000;
const int CHUNK = 256;                    // samples per I2S write (16 ms at 16 kHz)

static I2SClass i2s;
static TaskHandle_t task;
static SemaphoreHandle_t mtx;
static StreamBufferHandle_t sbuf;

enum Src { NONE, CLIP, STREAM };
static volatile Src src = NONE;
static char nowName[26] = "";
static uint32_t i2sRate = 0;

static File clip;                         // the playing clip, positioned in its data
static uint32_t clipLeft = 0, clipRate = 16000;
static int clipCh = 1;

static volatile bool streamEnded = false;
static volatile uint32_t lastDataAt = 0;
static uint32_t streamRate = 16000, primeMs = 300;
static size_t bufCap = 0;
static bool primed = false;
static volatile uint32_t dropped = 0;
static int flush = 0;                     // silent chunks still to write after a stop

// ---------------------------------------------------------------- WAV files

struct WavInfo { uint32_t rate; int ch; uint32_t dataOff, dataLen; };

// 16-bit PCM, mono or stereo, 8-48 kHz. Leaves the file at the start of the samples.
static bool parseWav(File &f, WavInfo &w, String *err = nullptr) {
  auto fail = [&](const char *m) { if (err) *err = m; return false; };
  uint8_t h[12];
  if (f.read(h, 12) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) return fail("not a WAV file");
  bool fmt = false;
  for (;;) {
    uint8_t c[8];
    if (f.read(c, 8) != 8) return fail("no audio data in the file");
    uint32_t len = c[4] | c[5] << 8 | c[6] << 16 | (uint32_t)c[7] << 24;
    if (!memcmp(c, "fmt ", 4)) {
      uint8_t b[16];
      if (len < 16 || f.read(b, 16) != 16) return fail("bad WAV header");
      int format = b[0] | b[1] << 8, bits = b[14] | b[15] << 8;
      w.ch = b[2] | b[3] << 8;
      w.rate = b[4] | b[5] << 8 | b[6] << 16 | (uint32_t)b[7] << 24;
      if (format != 1 || bits != 16) return fail("needs 16-bit PCM WAV");
      if (w.ch < 1 || w.ch > 2) return fail("needs mono or stereo");
      if (w.rate < 8000 || w.rate > 48000) return fail("sample rate must be 8-48 kHz");
      fmt = true;
      f.seek(f.position() + len - 16 + (len & 1));
    } else if (!memcmp(c, "data", 4)) {
      if (!fmt) return fail("bad WAV header");
      w.dataOff = f.position();
      w.dataLen = min(len, (uint32_t)(f.size() - w.dataOff));
      return true;
    } else f.seek(f.position() + len + (len & 1));
  }
}

bool clipNameOk(const char *n) {
  size_t len = strlen(n);
  if (len < 1 || len > 24) return false;
  for (const char *p = n; *p; p++) if (!(islower(*p) || isdigit(*p) || *p == '_' || *p == '-')) return false;
  return true;
}
String clipBase(const char *name) {
  String s = name; s.toLowerCase();
  if (s.endsWith(".wav")) s.remove(s.length() - 4);
  return s;
}
String clipPath(const char *name) { return "/clips/" + clipBase(name) + ".wav"; }

float audioClipSeconds(const char *name) {
  File f = LittleFS.open(clipPath(name), "r");
  WavInfo w;
  if (!f || !parseWav(f, w)) return 0;
  return w.dataLen / (float)(w.rate * w.ch * 2);
}

String clipsListJson() {
  JsonDocument d;
  d["free"] = LittleFS.totalBytes() - LittleFS.usedBytes();
  d["total"] = LittleFS.totalBytes();
  JsonArray a = d["clips"].to<JsonArray>();
  File dir = LittleFS.open("/clips");
  if (dir) for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
    String fn = f.name();
    if (!fn.endsWith(".wav")) continue;
    WavInfo w;
    JsonObject o = a.add<JsonObject>();
    o["name"] = fn.substring(0, fn.length() - 4);
    o["bytes"] = f.size();
    o["seconds"] = parseWav(f, w) ? roundf(w.dataLen / (float)(w.rate * w.ch * 2) * 10) / 10 : 0;
  }
  String s; serializeJson(d, s);
  return s;
}

// ---------------------------------------------------------------- playback

static void setRate(uint32_t r) {
  if (r == i2sRate) return;
  i2s.configureTX(r, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  i2sRate = r;
}

static void stopLocked() {                // with mtx held
  if (clip) clip.close();
  if (src != NONE) flush = 8;
  src = NONE;
  nowName[0] = 0;
}

static void audioTask(void *) {
  int16_t mono[CHUNK], out[CHUNK * 2];
  uint8_t raw[CHUNK * 4];
  for (;;) {
    int n = 0;
    bool silence = false;
    xSemaphoreTake(mtx, portMAX_DELAY);
    if (src == CLIP) {
      setRate(clipRate);
      size_t want = min((uint32_t)(CHUNK * clipCh * 2), clipLeft);
      size_t got = want ? clip.read(raw, want) : 0;
      clipLeft -= got;
      n = got / (2 * clipCh);
      const int16_t *s = (const int16_t *)raw;
      for (int i = 0; i < n; i++) mono[i] = clipCh == 2 ? (int16_t)(((int32_t)s[2 * i] + s[2 * i + 1]) / 2) : s[i];
      if (got == 0) stopLocked();
    } else if (src == STREAM) {
      setRate(streamRate);
      size_t have = xStreamBufferBytesAvailable(sbuf);
      if (!primed && (have >= streamRate * 2 * primeMs / 1000 || streamEnded)) primed = true;
      if (primed) n = xStreamBufferReceive(sbuf, mono, sizeof mono, 0) / 2;
      if (n == 0) {
        if ((streamEnded && primed) || millis() - lastDataAt > STREAM_IDLE_MS) {
          if (dropped) { logf("stream: %u bytes dropped (sent faster than real time)", (unsigned)dropped); dropped = 0; }
          stopLocked();
        } else { silence = true; primed = false; }   // ran dry: refill the buffer before playing on
      }
    }
    bool idle = src == NONE;
    xSemaphoreGive(mtx);

    if (n > 0) {
      float v = S.volume / 100.0f, g = v * v;   // a squared curve feels more even on the slider
      for (int i = 0; i < n; i++) {
        int32_t x = (int32_t)(mono[i] * g);
        out[2 * i] = out[2 * i + 1] = (int16_t)constrain(x, -32768, 32767);
      }
      i2s.write((uint8_t *)out, n * 4);
    } else if (silence || flush > 0) {
      memset(out, 0, 64 * 4);
      i2s.write((uint8_t *)out, 64 * 4);
      if (flush > 0) flush--;
    } else if (idle) {
      ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(100));
    }
  }
}

void audioBegin() {
  mtx = xSemaphoreCreateMutex();
  sbuf = xStreamBufferCreateWithCaps(STREAM_BUF, 1, MALLOC_CAP_SPIRAM);
  bufCap = STREAM_BUF;
  if (!sbuf) { bufCap = 16 * 1024; sbuf = xStreamBufferCreate(bufCap, 1); }
  if (!LittleFS.exists("/clips")) LittleFS.mkdir("/clips");
  i2s.setPins(PIN_I2S_BCLK, PIN_I2S_WS, PIN_I2S_DOUT);
  if (!i2s.begin(I2S_MODE_STD, 16000, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) { logf("audio: I2S failed to start"); return; }
  i2sRate = 16000;
  xTaskCreatePinnedToCore(audioTask, "audio", 6144, nullptr, 2, &task, 1);
}

const char *audioNow() { return nowName; }

bool audioPlay(const char *name, String &err) {
  String base = clipBase(name);
  if (!clipNameOk(base.c_str())) { err = "bad clip name"; return false; }
  File f = LittleFS.open(clipPath(name), "r");
  if (!f) { err = "no such clip: " + base; return false; }
  WavInfo w;
  if (!parseWav(f, w, &err)) return false;
  xSemaphoreTake(mtx, portMAX_DELAY);
  if (src == STREAM) { xSemaphoreGive(mtx); err = "a stream is playing"; return false; }
  stopLocked();
  clip = f; clipLeft = w.dataLen; clipRate = w.rate; clipCh = w.ch;
  strlcpy(nowName, base.c_str(), sizeof nowName);
  src = CLIP; flush = 0;
  xSemaphoreGive(mtx);
  xTaskNotifyGive(task);
  return true;
}

void audioStop() {
  if (!mtx) return;
  xSemaphoreTake(mtx, portMAX_DELAY);
  stopLocked();
  xSemaphoreGive(mtx);
  xTaskNotifyGive(task);
}

bool clipDelete(const char *name) {
  String base = clipBase(name);
  if (!clipNameOk(base.c_str())) return false;
  if (!strcmp(nowName, base.c_str())) audioStop();
  bool ok = LittleFS.remove(clipPath(name));
  if (ok) logf("clip \"%s\" deleted", base.c_str());
  return ok;
}

// ---------------------------------------------------------------- stream

static uint8_t carry; static bool hasCarry = false;

bool audioStreamStart(uint32_t rate, uint32_t bufferMs, String &err) {
  if (rate < 8000 || rate > 48000) { err = "rate must be 8000-48000"; return false; }
  // Wait for this much before playing (and again after running dry). Kept well inside the buffer.
  uint32_t maxMs = bufCap * 1000 / 2 / rate * 3 / 4;
  primeMs = constrain(bufferMs, (uint32_t)100, min((uint32_t)3000, maxMs));
  xSemaphoreTake(mtx, portMAX_DELAY);
  stopLocked();                           // a stream pre-empts a clip
  xStreamBufferReset(sbuf);
  hasCarry = false; dropped = 0;
  streamRate = rate; streamEnded = false; primed = false; lastDataAt = millis();
  strlcpy(nowName, "stream", sizeof nowName);
  src = STREAM; flush = 0;
  xSemaphoreGive(mtx);
  xTaskNotifyGive(task);
  return true;
}

void audioStreamData(const uint8_t *d, size_t n) {
  if (src != STREAM || !n) return;
  lastDataAt = millis();
  if (hasCarry) {                         // keep samples whole across odd-sized pieces
    uint8_t pair[2] = {carry, d[0]};
    if (xStreamBufferSend(sbuf, pair, 2, 0) < 2) dropped += 2;
    d++; n--; hasCarry = false;
  }
  if (n & 1) { carry = d[n - 1]; hasCarry = true; n--; }
  if (n && xStreamBufferSend(sbuf, d, n, 0) < n) dropped += n;
}

void audioStreamEnd() { streamEnded = true; xTaskNotifyGive(task); }

// ---------------------------------------------------------------- upload

static File up;
static String upName;
static size_t upTotal = 0, upGot = 0;
static bool upBad = false;

bool clipUploadBegin(const char *name, size_t total, String &err) {
  upName = clipBase(name);
  if (!clipNameOk(upName.c_str())) { err = "clip name: 1-24 of a-z 0-9 _ -"; return false; }
  if (total < 44) { err = "file too small"; return false; }
  size_t freeB = LittleFS.totalBytes() - LittleFS.usedBytes();
  if (total + 32 * 1024 > freeB) { err = "not enough space (" + String(freeB / 1024) + " KB free)"; return false; }
  if (up) up.close();
  up = LittleFS.open("/clips/.upload", "w");
  if (!up) { err = "couldn't write"; return false; }
  upTotal = total; upGot = 0; upBad = false;
  return true;
}

void clipUploadWrite(const uint8_t *d, size_t n) {
  if (!up || upBad) return;
  if (up.write(d, n) != n) upBad = true;
  upGot += n;
}

bool clipUploadEnd(String &err) {
  if (!up) { err = "upload didn't start"; return false; }
  up.close();
  if (upBad || upGot != upTotal) { LittleFS.remove("/clips/.upload"); err = upBad ? "write failed (storage full?)" : "upload incomplete"; return false; }
  File f = LittleFS.open("/clips/.upload", "r");
  WavInfo w;
  bool ok = f && parseWav(f, w, &err);
  if (f) f.close();
  if (!ok) { LittleFS.remove("/clips/.upload"); return false; }
  if (!strcmp(nowName, upName.c_str())) audioStop();
  String path = clipPath(upName.c_str());
  LittleFS.remove(path);
  LittleFS.rename("/clips/.upload", path);
  logf("clip \"%s\" saved (%.1f s)", upName.c_str(), w.dataLen / (float)(w.rate * w.ch * 2));
  return true;
}
