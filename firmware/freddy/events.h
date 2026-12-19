// The log and faults. Every module reports through here; the API pushes new lines to the pages.
#pragma once
#include <Arduino.h>

// A line for the log (shown on the Status page and on the serial monitor).
void logf(const char *fmt, ...);
// A fault: logged, shown as a red banner until cleared, and kept in the state.
void fault(const char *what, const char *fmt, ...);
void clearFaults();

// For the API: lines logged since the given sequence number.
struct LogLine { uint32_t seq; uint32_t ms; bool fault; char text[120]; };
const int LOG_LINES = 40;
uint32_t logSeq();                         // sequence number of the newest line
int logSince(uint32_t seq, LogLine *out, int max);
// The active fault list, as "what: why" strings.
String faultsJson();
bool hasFaults();
