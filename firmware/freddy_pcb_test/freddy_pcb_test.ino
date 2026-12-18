/*
  freddy_pcb_test: controller PCB bring-up, one subsystem at a time, from a web page

  Board: ESP32S3 Dev Module, USB CDC On Boot: Enabled. Arduino-ESP32 core 3.x.
  No extra libraries (built-in WebServer, Wire, ESP_I2S).
  WiFi: copy secrets.h.example to secrets.h (same file as freddy_web). Without it,
  Freddy starts an access point "Freddy" (password "fazbear1987") at http://192.168.4.1

    http://freddy.local   (redirects to the IP, which skips the sometimes-slow .local lookup)

  STOCK BOARD DISCONNECTED. Follow docs/revA-bringup.md, step 7: plug in one module and
  one Freddy cable at a time, with the adapter unplugged while you do.

  What it does (nothing moves until you press a button):
    Live:   VMOT, shoulder currents, shoulder home/top switches (raw H/L), eye switch, trigger, PIR, AS5600 angle
            Rev B switches read L when closed. Rev A can't read them (docs/phase2-pcb.md).
    I2C:    scan the Qwiic port (AS5600 = 0x36)
    Head:   eye LEDs on/off/dim, eye motor forward pulse
    Arms:   shoulder pulses (duty %, ms; capped at 1.5 s, trips at 2.5 A),
            elbow home / step / middle (resent every second, like the stock board)
    Audio:  1 s test tone through the amp, volume 1-100% (default 20%)

  Serial: x or space = stop everything, ? = version and address. The boot lines print
  before the serial monitor reconnects after a reset, so press ? to see them again.
*/

#include <WiFi.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <Wire.h>
#include <ESP_I2S.h>
#include "esp_task_wdt.h"
#include "freddy_pcb_pins.h"

#if __has_include("secrets.h")
#include "secrets.h"
#define HAVE_WIFI_SECRETS 1
#endif
#ifndef AP_PASS
#define AP_PASS "fazbear1987"
#endif

#define FW_VERSION "1.1.0"
const char *FW_BUILD = __DATE__ " " __TIME__;

const float DIV = 69.0f / 22.0f;           // VMON divider 47k / 22k
const float CS_MV_PER_A = 1120.0f;         // Pololu DRV8874 carrier: 2.49k on CS -> 1.12 V/A
const float TRIP_A = 2.5f;                 // shoulder pulse stops above this
const uint32_t PULSE_MAX_MS = 1500;
const int PIR_MV = 600;                    // PIR output only reaches ~1.3 V on motion

WebServer server(80);
I2SClass i2s;

// ---------------------------------------------------------------- state
struct Pulse { int in1, in2, dir; uint32_t start, ms; bool on; float peak; } shR, shL, eye;
int elbowPos[2] = {-700, -700};            // 0 = right (GPIO17), 1 = left (GPIO18)
bool elbowActive[2] = {false, false};
const int ELBOW_MIN = -700, ELBOW_MAX[2] = {350, 550};
uint32_t lastElbow = 0;
int ledPct = 0;
uint32_t toneUntil = 0;
bool swPullup = false;                     // test: internal pull-ups on the shoulder switch inputs
int toneVol = 20;                          // % of full scale (20% is about 0.1 W into the speaker)
String msg = "ready";
String i2cFound = "not scanned";

void say(const String &s) { msg = s; Serial.println("# " + s); }

// ---------------------------------------------------------------- outputs
// Slow-decay PWM (one input high, the other pulsed), as in the bench sketches.
void drive(Pulse &p, int dir, int pct) {
  int brake = 255 - constrain(pct, 0, 100) * 255 / 100;
  if (dir > 0) { ledcWrite(p.in1, 255); ledcWrite(p.in2, brake); }
  else         { ledcWrite(p.in2, 255); ledcWrite(p.in1, brake); }
}
void brake(Pulse &p) { ledcWrite(p.in1, 255); ledcWrite(p.in2, 255); }
void coast(Pulse &p) { ledcWrite(p.in1, 0); ledcWrite(p.in2, 0); }

void startPulse(Pulse &p, int dir, int pct, int ms, const char *name) {
  p.dir = dir; p.ms = constrain(ms, 50, (int)PULSE_MAX_MS); p.start = millis(); p.on = true; p.peak = 0;
  drive(p, dir, pct);
  say(String(name) + (dir > 0 ? " OUT1+" : " OUT2+") + " " + pct + "% for " + p.ms + " ms");
}

void ledSet(int pct) {                     // TB6612 B: BIN1 PWM, BIN2 low
  ledPct = constrain(pct, 0, 100);
  ledcWrite(PIN_EYE_L2, 0);
  ledcWrite(PIN_EYE_L1, ledPct * 1023 / 100);
}

void elbowSend(int which, int pos, int ms) {
  uint8_t f[9] = {0xAB, 0x01, 0x09, 0x41, (uint8_t)(pos & 0xFF), (uint8_t)((pos >> 8) & 0xFF),
                  (uint8_t)(ms & 0xFF), (uint8_t)((ms >> 8) & 0xFF), 0};
  uint32_t c = 0xAF;
  for (int i = 0; i < 8; i++) c += (9 - i) * f[i];
  f[8] = c & 0xFF;
  (which ? Serial2 : Serial1).write(f, 9);
}
void elbowGo(int which, int pos) {
  elbowPos[which] = constrain(pos, ELBOW_MIN, ELBOW_MAX[which]);
  elbowActive[which] = true;
  elbowSend(which, elbowPos[which], 800);
  lastElbow = millis();
  say(String(which ? "left" : "right") + " elbow -> " + elbowPos[which]);
}

void stopAll(const char *why) {
  brake(shR); brake(shL); brake(eye);
  shR.on = shL.on = eye.on = false;
  elbowActive[0] = elbowActive[1] = false;   // stop resending; the elbows hold where they are
  toneUntil = 0;
  say(String("STOP: ") + why);
}

// ---------------------------------------------------------------- inputs
float vmot()           { return analogReadMilliVolts(PIN_VMON) / 1000.0f * DIV; }
float amps(int pin)    { return analogReadMilliVolts(pin) / CS_MV_PER_A; }

int as5600Angle() {                         // raw 0..4095, or -1
  Wire.beginTransmission(0x36); Wire.write(0x0C);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(0x36, 2) != 2) return -1;
  return ((Wire.read() << 8) | Wire.read()) & 0x0FFF;
}
int as5600Status() {                        // MD (bit 5) = magnet detected
  Wire.beginTransmission(0x36); Wire.write(0x0B);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(0x36, 1) != 1) return -1;
  return Wire.read();
}

void scanI2C() {
  i2cFound = "";
  for (int a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      char b[24];
      snprintf(b, sizeof b, "0x%02X%s ", a, a == 0x36 ? " (AS5600)" : a == 0x40 ? " (INA219)" : a == 0x68 ? " (MPU6050)" : "");
      i2cFound += b;
    }
  }
  if (i2cFound == "") i2cFound = "nothing found";
  say("I2C scan: " + i2cFound);
}

// ---------------------------------------------------------------- audio
void toneChunk() {                          // feeds 440 Hz while a tone is playing
  static float ph = 0;
  int16_t buf[256 * 2];
  for (int i = 0; i < 256; i++) {
    int16_t s = (int16_t)(toneVol * 327 * sinf(ph));
    ph += 2 * PI * 440 / 16000; if (ph > 2 * PI) ph -= 2 * PI;
    buf[2 * i] = buf[2 * i + 1] = s;
  }
  i2s.write((uint8_t *)buf, sizeof buf);
}

// ---------------------------------------------------------------- web
const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Freddy PCB test</title>
<style>
:root{--bg:#f6f4ef;--card:#fff;--ink:#1d1d1f;--mute:#6b6b70;--line:#e2ded5;--bad:#c62828;--ok:#1f8a4c}
@media (prefers-color-scheme:dark){:root{--bg:#141416;--card:#1f1f23;--ink:#ececf0;--mute:#9a9aa3;--line:#33333a;--bad:#ff6b6b;--ok:#4cc27e}}
*{box-sizing:border-box}body{margin:0;font:15px/1.4 system-ui,sans-serif;background:var(--bg);color:var(--ink)}
main{max-width:820px;margin:0 auto;padding:12px 16px 40px}h1{font-size:18px;margin:4px 0}
h2{font-size:13px;text-transform:uppercase;letter-spacing:.06em;color:var(--mute);margin:20px 0 6px}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(150px,1fr));gap:8px}
.c{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:8px 10px}
.k{font-size:12px;color:var(--mute)}.v{font-size:20px;font-weight:650;font-variant-numeric:tabular-nums}
.row{display:flex;flex-wrap:wrap;gap:6px;align-items:center;margin:6px 0}
button{font:inherit;font-weight:600;padding:8px 12px;border-radius:8px;border:1px solid var(--line);background:var(--card);color:var(--ink)}
button.stop{background:var(--bad);color:#fff;border-color:var(--bad);width:100%;padding:12px}
input{width:70px;font:inherit;padding:6px;border-radius:6px;border:1px solid var(--line);background:var(--card);color:var(--ink)}
#msg{font:13px ui-monospace,monospace;color:var(--mute);margin-top:8px;min-height:18px}.lbl{min-width:90px}
</style></head><body><main>
<h1>Freddy PCB test <span class="k" id="ver"></span></h1>
<button class="stop" onclick="c('stop')">STOP</button><div id="msg"></div>
<h2>Live</h2><div class="grid" id="live"></div>
<h2>I2C (Qwiic)</h2><div class="row"><button onclick="c('scan')">Scan</button><span id="i2c" class="k"></span></div>
<h2>Head</h2>
<div class="row"><span class="lbl">Eye LEDs</span><button onclick="c('led',0)">Off</button><button onclick="c('led',20)">20%</button><button onclick="c('led',100)">100%</button></div>
<div class="row"><span class="lbl">Eye motor</span><input id="em" value="500"> ms <button onclick="c('eye',v('em'))">Forward pulse</button></div>
<h2>Shoulders</h2>
<div class="row"><span class="lbl">Duty</span><input id="sd" value="30"> % <span class="lbl"></span><input id="sm" value="300"> ms (max 1500)</div>
<div class="row"><span class="lbl">Right (J3)</span><button onclick="c('shr',1)">OUT1+</button><button onclick="c('shr',-1)">OUT2+</button></div>
<div class="row"><span class="lbl">Left (J6)</span><button onclick="c('shl',1)">OUT1+</button><button onclick="c('shl',-1)">OUT2+</button></div>
<div class="row"><span class="lbl">Switches</span><button onclick="c('pu')">Toggle pull-ups</button><span class="k">test: for open-collector sensors</span></div>
<h2>Elbows</h2>
<div class="row"><span class="lbl">Right (J4)</span><button onclick="c('elb',0,'home')">Home</button><button onclick="c('elb',0,'dn')">&minus;50</button><button onclick="c('elb',0,'up')">+50</button><button onclick="c('elb',0,'mid')">0</button></div>
<div class="row"><span class="lbl">Left (J7)</span><button onclick="c('elb',1,'home')">Home</button><button onclick="c('elb',1,'dn')">&minus;50</button><button onclick="c('elb',1,'up')">+50</button><button onclick="c('elb',1,'mid')">0</button></div>
<h2>Audio</h2><div class="row"><span class="lbl">Volume</span><input id="vol" value="20"> % <button onclick="c('tone',v('vol'))">Test tone (1 s)</button></div>
<script>
const $=id=>document.getElementById(id),v=id=>$(id).value;
function c(a,x='',y=''){fetch(`/c?a=${a}&x=${x}&y=${y}&d=${v('sd')}&m=${v('sm')}`).then(r=>r.text()).then(t=>$('msg').textContent=t)}
function card(k,val,s=''){return `<div class="c"><div class="k">${k}</div><div class="v">${val}</div><div class="k">${s}</div></div>`}
async function poll(){try{const j=await (await fetch('/s')).json();$('ver').textContent='v'+j.ver;$('msg').textContent=j.msg;$('i2c').textContent=j.i2c;
$('live').innerHTML=card('VMOT',j.vmot.toFixed(2)+' V')+card('Right shoulder',j.ar.toFixed(2)+' A','peak '+j.pr.toFixed(2)+' A')+card('Left shoulder',j.al.toFixed(2)+' A','peak '+j.pl.toFixed(2)+' A')
+card('Shoulder home sw','R '+(j.swr?'H':'L')+' / L '+(j.swl?'H':'L'),'rev B: L = arm down')+card('Shoulder top sw','R '+(j.tr?'H':'L')+' / L '+(j.tl?'H':'L'),'rev B: L = fully up')+card('Trigger',j.trig?'PRESSED':'idle')+card('PIR',j.pir+' mV',j.pir>600?'motion':'idle')
+card('Eye angle',j.ang<0?'&mdash;':(j.ang*360/4096).toFixed(1)+'&deg;',j.ang<0?'no AS5600':(j.mag?'magnet ok':'NO MAGNET'))+card('Eye switch (J9)',j.swe?'closed':'open')
+card('Elbows','R '+j.er+' / L '+j.el)}catch(e){}setTimeout(poll,400)}poll();
</script></main></body></html>)HTML";

void handleCmd() {
  String a = server.arg("a"), y = server.arg("y");
  int x = server.arg("x").toInt(), d = server.arg("d").toInt(), m = server.arg("m").toInt();
  if (a == "stop") stopAll("button");
  else if (a == "scan") scanI2C();
  else if (a == "led") { ledSet(x); say(String("eye LEDs ") + ledPct + "%"); }
  else if (a == "eye") startPulse(eye, 1, 100, x, "eye motor");
  else if (a == "shr") startPulse(shR, x, constrain(d, 10, 100), m, "right shoulder");
  else if (a == "shl") startPulse(shL, x, constrain(d, 10, 100), m, "left shoulder");
  else if (a == "elb") {
    int w = x ? 1 : 0;
    if (y == "home") elbowGo(w, ELBOW_MIN);
    else if (y == "mid") elbowGo(w, 0);
    else if (y == "up") elbowGo(w, elbowPos[w] + 50);
    else if (y == "dn") elbowGo(w, elbowPos[w] - 50);
  }
  else if (a == "pu") {
    swPullup = !swPullup;
    pinMode(PIN_SW_SH_R, swPullup ? INPUT_PULLUP : INPUT);
    pinMode(PIN_SW_SH_L, swPullup ? INPUT_PULLUP : INPUT);
    say(swPullup ? "switch pull-ups ON (an unplugged switch now reads ON)" : "switch pull-ups off");
  }
  else if (a == "tone") { toneVol = constrain(x, 1, 100); toneUntil = millis() + 1000; say(String("test tone 440 Hz, 1 s at ") + toneVol + "%"); }
  server.send(200, "text/plain", msg);
}

void handleStatus() {
  int ang = as5600Angle(), st = ang < 0 ? -1 : as5600Status();
  char b[512];
  snprintf(b, sizeof b,
    "{\"ver\":\"%s\",\"msg\":\"%s\",\"i2c\":\"%s\",\"vmot\":%.2f,\"ar\":%.2f,\"al\":%.2f,\"pr\":%.2f,\"pl\":%.2f,"
    "\"swr\":%d,\"swl\":%d,\"tr\":%d,\"tl\":%d,\"swe\":%d,\"trig\":%d,\"pir\":%d,\"ang\":%d,\"mag\":%d,\"er\":%d,\"el\":%d}",
    FW_VERSION, msg.c_str(), i2cFound.c_str(), vmot(), amps(PIN_CS_R), amps(PIN_CS_L), shR.peak, shL.peak,
    digitalRead(PIN_SW_SH_R), digitalRead(PIN_SW_SH_L), digitalRead(PIN_SW_TOP_R), digitalRead(PIN_SW_TOP_L),
    digitalRead(PIN_SW_EYE) == LOW,
    digitalRead(PIN_TRIG) == LOW, (int)analogReadMilliVolts(PIN_PIR), ang, st >= 0 && (st & 0x20), elbowPos[0], elbowPos[1]);
  server.send(200, "application/json", b);
}

void printInfo() {
  Serial.printf("# freddy_pcb_test v%s (%s)\n", FW_VERSION, FW_BUILD);
  if (WiFi.status() == WL_CONNECTED) Serial.printf("# http://freddy.local  or  http://%s\n", WiFi.localIP().toString().c_str());
  else Serial.printf("# access point \"Freddy\" (password %s): http://%s\n", AP_PASS, WiFi.softAPIP().toString().c_str());
}

void setupWifi() {
  WiFi.setHostname("freddy");
  bool joined = false;
#ifdef HAVE_WIFI_SECRETS
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) delay(250);
  joined = WiFi.status() == WL_CONNECTED;
#endif
  if (!joined) {
    WiFi.mode(WIFI_AP);
    WiFi.softAP("Freddy", AP_PASS);
  }
  if (MDNS.begin("freddy")) MDNS.addService("http", "tcp", 80);
}

// ---------------------------------------------------------------- setup / loop
void setup() {
  shR = {PIN_SH_R_IN1, PIN_SH_R_IN2}; shL = {PIN_SH_L_IN1, PIN_SH_L_IN2}; eye = {PIN_EYE_M1, PIN_EYE_M2};
  for (Pulse *p : {&shR, &shL, &eye}) { ledcAttach(p->in1, 20000, 8); ledcAttach(p->in2, 20000, 8); coast(*p); }
  ledcAttach(PIN_EYE_L1, 20000, 10); ledcAttach(PIN_EYE_L2, 20000, 10); ledSet(0);
  for (int p : {PIN_SW_SH_R, PIN_SW_SH_L, PIN_SW_EYE, PIN_TRIG}) pinMode(p, INPUT);   // pulls are on the board
  // Top switches: rev B only (pull-ups on the board). On rev A these pins are unconnected, so
  // the internal pull-up keeps them from floating (they read H).
  for (int p : {PIN_SW_TOP_R, PIN_SW_TOP_L}) pinMode(p, INPUT_PULLUP);
  analogSetAttenuation(ADC_11db);
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);
  for (uint32_t t0 = millis(); !Serial && millis() - t0 < 3000;) delay(10);   // give the monitor a moment to reconnect
  Serial1.begin(9600, SERIAL_8N1, -1, PIN_ELBOW_R_TX);
  Serial2.begin(9600, SERIAL_8N1, -1, PIN_ELBOW_L_TX);
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 100000);
  i2s.setPins(PIN_I2S_BCLK, PIN_I2S_WS, PIN_I2S_DOUT);
  if (!i2s.begin(I2S_MODE_STD, 16000, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) Serial.println("# I2S failed to start");
  delay(1000);
  setupWifi();
  printInfo();
  server.on("/", [] {
    // Reached by name (freddy.local)? Send the browser to the IP: .local lookups can stall
    // for ~5 s at random, and after this one the page and its requests skip them.
    String ip = WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
    String host = server.hostHeader();
    if (host.length() && host != ip && !host.startsWith(ip + ":")) {
      server.sendHeader("Location", "http://" + ip + "/", true);
      server.send(302, "text/plain", "");
      return;
    }
    server.send_P(200, "text/html", PAGE);
  });
  server.on("/c", handleCmd);
  server.on("/s", handleStatus);
  server.begin();
  scanI2C();
  // Watchdog: a hang resets the chip, which drops the motor pins.
  esp_task_wdt_config_t wdt = {.timeout_ms = 3000, .idle_core_mask = 0, .trigger_panic = true};
  if (esp_task_wdt_reconfigure(&wdt) != ESP_OK) esp_task_wdt_init(&wdt);
  esp_task_wdt_add(NULL);
  say("ready. Nothing moves until you press a button.");
}

void loop() {
  esp_task_wdt_reset();
  server.handleClient();
  while (Serial.available()) { char ch = Serial.read(); if (ch == 'x' || ch == ' ') stopAll("serial"); else if (ch == '?') printInfo(); }
  uint32_t now = millis();

  // shoulder pulses: end on time or trip on current
  Pulse *sh[2] = {&shR, &shL}; int csPin[2] = {PIN_CS_R, PIN_CS_L};
  for (int i = 0; i < 2; i++) {
    Pulse &p = *sh[i];
    if (!p.on) continue;
    float a = amps(csPin[i]);
    if (a > p.peak) p.peak = a;
    if (a > TRIP_A && now - p.start > 100) { brake(p); p.on = false; say(String(i ? "left" : "right") + " shoulder TRIPPED at " + a + " A"); }
    else if (now - p.start >= p.ms) { brake(p); p.on = false; say(String(i ? "left" : "right") + " shoulder done, peak " + p.peak + " A"); }
  }
  if (eye.on && now - eye.start >= eye.ms) { brake(eye); eye.on = false; say("eye pulse done"); }

  // elbows: resend once a second after the first command (the stock board does)
  if ((elbowActive[0] || elbowActive[1]) && now - lastElbow > 1000) {
    for (int w = 0; w < 2; w++) if (elbowActive[w]) elbowSend(w, elbowPos[w], 800);
    lastElbow = now;
  }

  static int silence = 0;                  // a few blank chunks after a tone, so the DMA doesn't repeat the last one
  if (toneUntil && (int32_t)(toneUntil - now) > 0) { toneChunk(); silence = 8; }
  else {
    toneUntil = 0;
    if (silence > 0) { int16_t z[512] = {0}; i2s.write((uint8_t *)z, sizeof z); silence--; }
  }

  // status LED: slow green heartbeat
  static uint32_t hb = 0;
  static bool lit = false;
  if (now - hb > 1000) { hb = now; lit = true; rgbLedWrite(PIN_STATUS_LED, 0, 12, 0); }
  else if (lit && now - hb > 80) { lit = false; rgbLedWrite(PIN_STATUS_LED, 0, 0, 0); }
}
