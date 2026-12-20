// Audio: the MAX98357A amp over I2S, fed by its own FreeRTOS task. One source at a time:
// a clip (a 16-bit PCM WAV in LittleFS /clips) or a live stream (PCM over the WebSocket).
// A stream pre-empts a clip; STOP silences everything. Volume is a setting (software gain).
#pragma once
#include <Arduino.h>

void audioBegin();

// Clips. Names: 1-24 of a-z 0-9 _ - (".wav" optional when asking for one).
bool audioPlay(const char *clip, String &err);
void audioStop();
const char *audioNow();               // "" (silent), a clip name, or "stream"
float audioClipSeconds(const char *clip);   // 0 if missing
bool clipNameOk(const char *name);    // name without ".wav"
String clipBase(const char *name);    // strips ".wav", lowercases
String clipsListJson();               // {"free":bytes,"total":bytes,"clips":[{"name","seconds","bytes"}]}
bool clipDelete(const char *name);
String clipPath(const char *name);

// Upload (from the web server task): begin, write chunks, end. One at a time.
bool clipUploadBegin(const char *name, size_t total, String &err);
void clipUploadWrite(const uint8_t *d, size_t n);
bool clipUploadEnd(String &err);

// Live stream: 16-bit mono little-endian PCM. Starts playing once bufferMs is buffered (300 ms
// suits speech; music likes 1-2 s), and waits for that much again if it runs dry. Ends after
// stream_end once drained, after 1 s with no data, or when the sending connection closes.
bool audioStreamStart(uint32_t rate, uint32_t bufferMs, String &err);
void audioStreamData(const uint8_t *d, size_t n);   // safe from the web server task
void audioStreamEnd();
