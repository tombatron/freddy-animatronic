#include "elbows.h"
#include "config.h"
#include "settings.h"
#include "events.h"
#include "freddy_pcb_pins.h"

const uint32_t KEEPALIVE_MS = 1060;   // the stock board resends the active command about this often

static int pos[2] = {ELBOW_MIN_R, ELBOW_MIN_L};
static int moveMs[2] = {1500, 1500};
static bool active[2] = {false, false};
static uint32_t lastSend[2] = {0, 0};

static HardwareSerial &port(int side) { return side == LEFT ? Serial2 : Serial1; }

static void send(int side, int p, int ms) {
  uint8_t f[9] = {0xAB, 0x01, 0x09, 0x41, (uint8_t)(p & 0xFF), (uint8_t)((p >> 8) & 0xFF),
                  (uint8_t)(ms & 0xFF), (uint8_t)((ms >> 8) & 0xFF), 0};
  uint32_t c = 0xAF;
  for (int i = 0; i < 8; i++) c += (9 - i) * f[i];
  f[8] = c & 0xFF;
  port(side).write(f, 9);
  lastSend[side] = millis();
}

void elbowsBegin() {
  Serial1.begin(9600, SERIAL_8N1, -1, PIN_ELBOW_R_TX);
  Serial2.begin(9600, SERIAL_8N1, -1, PIN_ELBOW_L_TX);
}

int elbowMin(int side) { return (int)S.elMin[side]; }
int elbowMax(int side) { return max((int)S.elMax[side], elbowMin(side) + 50); }   // never inverted

void elbowTo(int side, int p, int ms) {
  p = constrain(p, elbowMin(side), elbowMax(side));
  ms = constrain(ms, 200, 5000);
  pos[side] = p; moveMs[side] = ms; active[side] = true;
  send(side, p, ms);
}

int elbowPos(int side) { return pos[side]; }

void elbowsHold() { active[0] = active[1] = false; }

void elbowsStep(uint32_t now) {
  for (int s = 0; s < 2; s++)
    if (active[s] && now - lastSend[s] >= KEEPALIVE_MS) send(s, pos[s], moveMs[s]);
}
