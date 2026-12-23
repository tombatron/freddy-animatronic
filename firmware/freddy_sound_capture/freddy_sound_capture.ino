// Freddy stock show sound capture
// Records the stock control box's speaker output with the ESP32's ADC, so the stock show's
// sound can be replayed by the custom firmware. Listen only. Made from Phase 1 parts: two
// 47k/22k dividers and an ESP32-S3.
//
// Wiring (the speaker stays connected to the box: it's the amp's load):
//   speaker lead A -> 47k -> GPIO1, with 22k from GPIO1 to GND
//   speaker lead B -> 47k -> GPIO2, with 22k from GPIO2 to GND
//   ESP32 GND -> the stock box's ground (the power breakout's -, or any ground on Freddy's cables)
// Never connect a speaker lead straight to ground: the amp may drive both leads ("bridged").
// Recording the difference between the two leads works whether it's bridged or not.
//
// Use (Linux):
//   stty -F /dev/ttyACM0 raw -echo && cat /dev/ttyACM0 > show.raw     (leave running)
//   in another terminal:  printf r > /dev/ttyACM0      then press Freddy's trigger
//   it records 40 s and stops by itself; then Ctrl-C the cat, and:
//   python3 tools/sound_capture_to_wav.py show.raw stock-show.wav
// The BOOT button also starts a recording.
//
// Output: a text line "#FREDDYSND <rate> <samples>\n", then that many 16-bit little-endian
// samples (lead A minus lead B, raw ADC counts x 8), then "#END\n".

const int PIN_A = 1, PIN_B = 2, BOOT_BTN = 0;
const uint32_t RATE = 16000;                 // samples per second
const uint32_t SECONDS = 40;
const uint32_t PERIOD_US = 1000000 / RATE;
const int BUF = 512;

void record() {
  const uint32_t total = RATE * SECONDS;
  Serial.printf("#FREDDYSND %lu %lu\n", (unsigned long)RATE, (unsigned long)total);
  int16_t buf[BUF];
  int n = 0;
  uint32_t next = micros(), late = 0;
  for (uint32_t i = 0; i < total; i++) {
    while ((int32_t)(micros() - next) < 0) {}
    if ((int32_t)(micros() - next) > (int32_t)PERIOD_US) late++;
    next += PERIOD_US;
    int a = analogRead(PIN_A), b = analogRead(PIN_B);
    buf[n++] = (int16_t)constrain((a - b) * 8, -32768, 32767);
    if (n == BUF) { Serial.write((uint8_t *)buf, sizeof buf); n = 0; }
  }
  if (n) Serial.write((uint8_t *)buf, n * 2);
  Serial.printf("#END late=%lu\n", (unsigned long)late);
}

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
  pinMode(BOOT_BTN, INPUT_PULLUP);
}

void loop() {
  if (Serial.available() && Serial.read() == 'r') record();
  if (digitalRead(BOOT_BTN) == LOW) { delay(30); if (digitalRead(BOOT_BTN) == LOW) record(); }
}
