// Freddy stock show capture
// Records everything the stock control box does during one show, so it can be turned into a
// show file for the custom firmware (tools/stock_to_show.py). Listen only, except the optional
// trigger output. Freddy is plugged into the SPARE stock box through the Phase 1 breakouts, with
// his real arms, so the box sees its shoulder switches and runs its normal show.
//
// Wiring (every analog input through a 47k/22k divider: 7.6V reads as 2.4V):
//   GPIO1   R shoulder motor, black      (arm cable 1)
//   GPIO2   R shoulder motor, red
//   GPIO3   L shoulder motor, black
//   GPIO4   L shoulder motor, red
//   GPIO5   R home switch, yellow        (arm cable 3; 0V at home, ~3.45V raised)
//   GPIO6   L home switch, yellow
//   GPIO7   eye motor, orange            (head cable 3; switched to ground)
//   GPIO8   eye LEDs, yellow             (head cable 2)
//   GPIO9   eye LEDs, white
//   GPIO10  speaker +                    (either lead, at the stock box's speaker terminals)
//   GPIO11  speaker -
//   GPIO12  trigger jack tip             (to see the press)
//   GPIO13  supply + (power breakout)
//   GPIO17  R elbow signal, via 1k (no divider: it's a ~3.3V line; check it's under 3.6V first)
//   GPIO18  L elbow signal, via 1k
//   GPIO21  optional trigger output: to an optocoupler (PC817: GPIO21 -> 330R -> anode, cathode
//           -> GND; transistor side across the trigger jack's tip and sleeve), or leave it off
//           and press your own trigger button
//   ESP32 GND -> Freddy's ground (the power breakout's -). Without it every reading is garbage.
//
// Use (115200 baud, or just: cat /dev/ttyACM0 | tee capture.txt):
//   g  start a 45 s recording and press the trigger (needs the GPIO21 optocoupler)
//   r  start a 45 s recording and wait for you to press the trigger yourself
//   s  stop recording now
//   v  print one line of live voltages (to check the wiring with Freddy idle)
// The BOOT button does the same as 'r'.
//
// Output, all times in ms from the start of the recording:
//   # comments and the header
//   A,t,<13 channel averages in volts x100>,spk     every 10 ms: averages over the window; spk is the
//                                                   biggest |speaker+ - speaker-| in it (x100)
//   E,t,R|L,pos,ms,ok                               every elbow frame (ok = checksum matches)
//   T,t                                             the trigger was pressed (output pulse, or the tip
//                                                   line dropping)
//   END,t

const int AIN[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13};
const char *NAMES[] = {"rBlk", "rRed", "lBlk", "lRed", "rHome", "lHome", "eyeMot", "ledY", "ledW", "spkA", "spkB", "trig", "vin"};
const int N = sizeof(AIN) / sizeof(AIN[0]);
const int SPK_A = 9, SPK_B = 10, TRIG = 11;     // indexes into AIN
const float DIV = (47.0f + 22.0f) / 22.0f;     // divider ratio (3.14)
const int RX_R = 17, RX_L = 18, TRIG_OUT = 21, BOOT_BTN = 0;
const uint32_t WINDOW_MS = 10, RECORD_MS = 45000;

bool recording = false;
uint32_t t0 = 0, trigOffAt = 0;
bool trigSeen = false;
float trigIdle = -1;                              // the tip's resting voltage, learned in the first 200 ms

uint8_t chk(const uint8_t *f) {
  uint32_t s = 0xAF;
  for (int i = 0; i < 8; i++) s += (uint32_t)(9 - i) * f[i];
  return s & 0xFF;
}

struct Rx { HardwareSerial *port; char side; uint8_t buf[9]; int n; };
Rx rx[2] = {{&Serial1, 'R', {}, 0}, {&Serial2, 'L', {}, 0}};

void readElbows() {
  for (auto &e : rx) {
    while (e.port->available()) {
      uint8_t b = e.port->read();
      if (e.n == 0 && b != 0xAB) continue;          // wait for the sync byte
      e.buf[e.n++] = b;
      if (e.n == 9) {
        if (recording) {
          int16_t pos = (int16_t)(e.buf[4] | (e.buf[5] << 8));
          uint16_t ms = e.buf[6] | (e.buf[7] << 8);
          Serial.printf("E,%lu,%c,%d,%u,%d\n", (unsigned long)(millis() - t0), e.side, pos, ms, chk(e.buf) == e.buf[8]);
        }
        e.n = 0;
      }
    }
  }
}

void start(bool pressTrigger) {
  Serial.printf("# freddy stock show capture, %lu ms windows, divider %.3f\n", (unsigned long)WINDOW_MS, DIV);
  Serial.print("# A,t");
  for (int i = 0; i < N; i++) Serial.printf(",%s", NAMES[i]);
  Serial.print(",spk\n");
  t0 = millis();
  recording = true;
  trigSeen = false;
  trigIdle = -1;
  if (pressTrigger) {
    digitalWrite(TRIG_OUT, HIGH);
    trigOffAt = t0 + 300;
    trigSeen = true;
    Serial.print("T,0\n");
  } else Serial.print("# press the trigger now\n");
}

void stop() {
  if (!recording) return;
  recording = false;
  Serial.printf("END,%lu\n", (unsigned long)(millis() - t0));
}

void printLive() {
  Serial.print("# live (V):");
  for (int i = 0; i < N; i++) Serial.printf(" %s=%.2f", NAMES[i], analogReadMilliVolts(AIN[i]) * DIV / 1000.0f);
  Serial.print("\n");
}

void setup() {
  Serial.begin(115200);
  Serial1.begin(9600, SERIAL_8N1, RX_R, -1);
  Serial2.begin(9600, SERIAL_8N1, RX_L, -1);
  pinMode(TRIG_OUT, OUTPUT);
  digitalWrite(TRIG_OUT, LOW);
  pinMode(BOOT_BTN, INPUT_PULLUP);
  analogReadResolution(12);
  delay(1500);
  Serial.print("# freddy_show_capture: g = record + press trigger, r = record (you press), s = stop, v = live voltages\n");
}

void loop() {
  if (Serial.available()) {
    char c = Serial.read();
    if (c == 'g' && !recording) start(true);
    else if (c == 'r' && !recording) start(false);
    else if (c == 's') stop();
    else if (c == 'v') printLive();
  }
  if (!recording && digitalRead(BOOT_BTN) == LOW) { delay(30); if (digitalRead(BOOT_BTN) == LOW) start(false); }
  if (trigOffAt && millis() >= trigOffAt) { digitalWrite(TRIG_OUT, LOW); trigOffAt = 0; }
  readElbows();
  if (!recording) return;

  // One 10 ms window: average every channel, and track the speaker's biggest swing.
  uint32_t winStart = millis();
  uint32_t sum[N] = {0};
  int passes = 0, spkMax = 0;
  while (millis() - winStart < WINDOW_MS) {
    int mv[N];
    for (int i = 0; i < N; i++) { mv[i] = analogReadMilliVolts(AIN[i]); sum[i] += mv[i]; }
    spkMax = max(spkMax, abs(mv[SPK_A] - mv[SPK_B]));
    passes++;
    readElbows();                                   // the UART FIFOs are small: keep draining
  }
  uint32_t t = winStart - t0;
  Serial.printf("A,%lu", (unsigned long)t);
  for (int i = 0; i < N; i++) Serial.printf(",%d", (int)(sum[i] / passes * DIV / 10));
  Serial.printf(",%d\n", (int)(spkMax * DIV / 10));

  // A press on the trigger line: the contact pulls the tip well below where it rests.
  float trigV = sum[TRIG] / passes * DIV;
  if (t < 200) trigIdle = max(trigIdle, trigV);
  else if (!trigSeen && trigIdle > 1000 && trigV < trigIdle * 0.5f) { trigSeen = true; Serial.printf("T,%lu\n", (unsigned long)t); }
  if (t >= RECORD_MS) stop();
}
