// Shows: timelines of API commands, stored as JSON files in LittleFS (/shows/<name>.json).
//
//   {"name": "Demo wave", "length": 11,          (length optional: seconds; else ends after the last step)
//    "rest": true,                               (optional, default true: home everything at the end)
//    "steps": [ {"t": 0.0, "do": "leds", "effect": "steady", "level": 80},
//               {"t": 0.2, "do": "shoulder", "side": "R", "to": "up"}, ... ]}
//
// Each step is an API command run at time t (seconds from the start): "do" is the command name and
// the other fields are its arguments (shoulder, elbow, eyes, leds, home). Steps on different parts
// overlap naturally. {"do":"sound","clip":"laugh"} plays a clip. {"do":"say","text":"...","voice":"creepy"}
// is spoken: the page renders it to a clip ("_say-xxxxxxxx") when the show is saved and adds "clip".
#pragma once
#include <Arduino.h>

void showsBegin();                                // mount LittleFS; adds the demo show if there are none
void showStep(uint32_t now);

// Homes everything first (or, with from > 0, puts each part where the steps before that point leave
// it), waits until the parts are there, then starts the clock at `from` seconds.
bool showPlay(const char *name, String &err, float from = 0);
bool showPreparing();                             // still getting into the starting position
void showStop(const char *why);                   // ends the show where it is (STOP brakes everything too)
bool showRunning();
const char *showName();                           // "" when none
float showElapsed();                              // seconds
float showLength();                               // seconds (estimated when the file has no length)

// Files. Names: 1-24 of a-z 0-9 _ -
bool showNameOk(const char *name);
String showsListJson();                           // [{"name":"demo","title":"Demo wave","length":11,"steps":11},...]
bool showRead(const char *name, String &out);
bool showSave(const char *name, const char *json, size_t len, String &err);   // validates first
bool showDelete(const char *name);
