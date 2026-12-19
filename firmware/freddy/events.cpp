#include "events.h"
#include <stdarg.h>

static LogLine ring[LOG_LINES];
static uint32_t seqNext = 1;
static SemaphoreHandle_t lock = xSemaphoreCreateMutex();

struct Fault { char what[24]; char why[96]; };
static Fault faults[6];
static int faultCount = 0;

static void add(bool isFault, const char *text) {
  xSemaphoreTake(lock, portMAX_DELAY);
  LogLine &l = ring[seqNext % LOG_LINES];
  l.seq = seqNext++;
  l.ms = millis();
  l.fault = isFault;
  strlcpy(l.text, text, sizeof l.text);
  xSemaphoreGive(lock);
  Serial.printf("%s%s\n", isFault ? "! " : "# ", text);
}

void logf(const char *fmt, ...) {
  char b[120];
  va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  add(false, b);
}

void fault(const char *what, const char *fmt, ...) {
  char why[96];
  va_list ap; va_start(ap, fmt); vsnprintf(why, sizeof why, fmt, ap); va_end(ap);
  char line[120];
  snprintf(line, sizeof line, "%s: %s", what, why);
  add(true, line);
  xSemaphoreTake(lock, portMAX_DELAY);
  int i = 0;
  while (i < faultCount && strcmp(faults[i].what, what) != 0) i++;   // one entry per source, newest wins
  if (i == faultCount) {
    if (faultCount == (int)(sizeof faults / sizeof faults[0])) { memmove(faults, faults + 1, sizeof(Fault) * (faultCount - 1)); i = faultCount - 1; }
    else faultCount++;
  }
  strlcpy(faults[i].what, what, sizeof faults[i].what);
  strlcpy(faults[i].why, why, sizeof faults[i].why);
  xSemaphoreGive(lock);
}

void clearFaults() {
  xSemaphoreTake(lock, portMAX_DELAY);
  faultCount = 0;
  xSemaphoreGive(lock);
  logf("faults cleared");
}

bool hasFaults() { return faultCount > 0; }

uint32_t logSeq() { return seqNext - 1; }

int logSince(uint32_t seq, LogLine *out, int max) {
  xSemaphoreTake(lock, portMAX_DELAY);
  uint32_t first = seqNext > LOG_LINES ? seqNext - LOG_LINES : 1;
  if (seq + 1 > first) first = seq + 1;
  int n = 0;
  for (uint32_t s = first; s < seqNext && n < max; s++) out[n++] = ring[s % LOG_LINES];
  xSemaphoreGive(lock);
  return n;
}

static void jsonEsc(String &o, const char *s) {
  for (; *s; s++) {
    if (*s == '"' || *s == '\\') { o += '\\'; o += *s; }
    else if ((uint8_t)*s < 0x20) o += ' ';
    else o += *s;
  }
}

String faultsJson() {
  String o = "[";
  xSemaphoreTake(lock, portMAX_DELAY);
  for (int i = 0; i < faultCount; i++) {
    if (i) o += ',';
    o += "{\"what\":\""; jsonEsc(o, faults[i].what); o += "\",\"why\":\""; jsonEsc(o, faults[i].why); o += "\"}";
  }
  xSemaphoreGive(lock);
  return o + "]";
}
