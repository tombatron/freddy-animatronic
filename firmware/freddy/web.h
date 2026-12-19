// WiFi, the web server, the /api WebSocket, and over-the-air updates.
#pragma once
#include <Arduino.h>

void webBegin();
void webStep(uint32_t now);
bool netUp();
