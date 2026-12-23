# Freddy firmware plan

The final controller software for the rev A board (and rev B). This is the plan to argue with before any code: what it does, how it's built, the formats and messages, and the order to build it in.

## Goals

From the planning session (Dec 2026):

1. **Live control and shows, both in v1.** Drive Freddy by hand from a phone, and run shows fired by the PIR, the trigger jack or a web button. The first show is the stock show, recreated.
2. **A web show builder,** so custom shows can be made without code.
3. **Sound:** saved clips; type text and Freddy says it in a scary voice; a voice changer.
4. **A PC API from day one,** so AI and better voices can be added later without touching the firmware.

And from the rest of the project: reliability over cleverness, simple controls (the eyes work by auto-calibration and five positions), and nothing that needs the enclosure opened for routine changes.

## Architecture

```
        phone / PC browser                       PC (later)
   control page · show builder · voice      AI, Piper voices, camera
                 │  WebSocket + HTTP                │  same API
                 └──────────────┬───────────────────┘
┌───────────────────────────────┴──────────────────────────────────┐
│ ESP32-S3                                                          │
│  web server ── API (commands in, state out) ── show engine        │
│                        │                         │               │
│                     safety (watchdog, STOP, limits, cooldown)     │
│                        │                                          │
│  drivers: shoulders · elbows · eyes · LEDs · audio · inputs       │
│  storage: LittleFS (shows, clips, settings) · OTA updates         │
└──────────────────────────────────────────────────────────────────┘
```

Everything the page can do goes through the API, and so does everything the show engine does. There is one way to move Freddy, which keeps safety in one place.

## Drivers

Each driver owns its hardware, never blocks, and is stepped from `loop()` (or its own FreeRTOS task where noted). Each takes high-level commands and reports state.

### Shoulders (DRV8874 ×2)

- **Commands:** `up`, `down`, `to(fraction)` (0 = rest, 1 = up), `stop`.
- **Rev A has no position feedback** (the limit switches can't be read). Position is estimated from drive time:
  - **Home** = lower at low duty until **contact** is detected (below), then stop. In the slow phases (homing, final approach) contact is also an absolute check: the current staying above a fraction (0.6) of what a stalled motor draws at that duty, worked out from VMOT and the 2 Ω winding. That covers starting already against the stop, where a learned baseline would be the stall current itself. That's position 0. Done at boot and after any STOP.
  - **Limit switches (1.3.0+, setting `swMode`: 0 none, 1 rev A bodge, 2 rev B):** the home switch rides a cam and closes some way *above* the bottom (found on the bench, 1.3.5), so it isn't the bottom: lowering and homing run at normal power until it closes, then finish gently to contact. The top switch is the true top: Raise drives to it (time-limited) and calibration times the full raise to it, then the full lower to contact. Contact detection and the hard trip stay on; home and top closed together is a wiring fault. Lift power must keep the normal lifting current under the trip (75% tripped at 2.7 A while climbing; 55% works).
  - **"Up" is set by time:** (without switches) each arm's *raise time* (a setting) decides how high Raise goes; the lift current is close to stall, so the top stop can't be detected reliably and is never used. **Arm calibration** (Settings, one button per arm): find the bottom gently, raise for the raise time, then time the lower back to the bottom (where contact is clear) and save it, so the position estimate matches. (1.1.0 tried timing a full lift to the top stop: contact wasn't detectable there and the arm pushed against the top until the hard trip. Fixed in 1.2.0.)
  - **Lower** at full duty for most of the travel, then a short low-duty final approach that ends on the stall.
- **Rev B:** the home and top switches replace the estimates (`PIN_SW_SH_*`, `PIN_SW_TOP_*`, LOW = closed). Same commands, so shows don't change.
- **Contact detection (catch the stall as it starts):** a motor that hits a stop slows, loses back-EMF, and its current climbs over ~20–50 ms before reaching full stall. So each move learns its own running current (a moving average once the start-up surge has passed, ~300 ms in) and calls it contact when the current rises well above that baseline (for example 1.6× and at least +0.4 A) for 30 ms. That fires at the start of the climb, and because the final approach is at low duty, the arm touches the stop gently and is stopped within a few tens of ms. Thresholds are settings, tuned in milestone 1 from logged current traces.
- **Protection:** a hard current trip as the backstop (sustained above 2.5 A for 250 ms, not a single sample), a maximum run time per move, and a slew-limited start so the motor doesn't jump.
- **Not planned:** sensorless position by counting commutator ripple in the current. Possible in principle, but finicky; contact detection plus timed moves is enough.

### Elbows (serial, GPIO17/18)

- **Commands:** `to(position, ms)`, clamped to each arm's range using limits that are settings (Settings → Elbows, 1.4.0+), defaulting to right −700…290 and left −690…−120 as found on the bench, and never past each servo's hard range (right −700…350, left −700…550). Past the left's −120 the elbow hits its stop and the servo lets go after ~3 s; the left hunts at −700. Home is −700 on the right and −690 on the left (the left elbow hunts at −700).
- **Keep-alive:** resend the active command every 1.06 s, as the stock board does.
- **No feedback.** The page shows the last commanded position. On boot, both are sent home.

### Eyes (TB6612 A + AS5600)

- From `freddy_head_web`: a one-sweep automatic calibration (stored), five positions (−100, −50, 0, 50, 100), forward-only seeks that brake early by the learned coast, and one retry.
- **Commands:** `to(position)`, `sweep(on)` (the stock-style continuous sweep), `calibrate`.
- If the magnet reading is lost, the eyes stop and report it; shows carry on without them.

### LEDs (TB6612 B)

- **Commands:** `level(%)`, `effect(steady | breathe | flicker | stock_flicker)`, `off`.

### Audio (MAX98357A over I2S, its own FreeRTOS task)

- One mixer-less player that takes **one source at a time**: a clip from flash, or the live stream.
- **Format everywhere:** 16 kHz, 16-bit, mono PCM (WAV on flash). Mono 16 kHz is plenty for a 2-inch speaker, and it keeps clips small.
- **Stream input:** binary WebSocket frames of raw PCM, with a **300 ms jitter buffer in PSRAM** (the N16R8 has 8 MB, so buffers are cheap). Underruns play silence, and the stream ends after 1 s of silence.
- **Volume** is a setting (software gain). The amp's hardware gain stays at 9 dB.
- A stream **pre-empts** a clip, and STOP silences everything.
- **Built (1.6.0):** clips are any 16-bit PCM WAV (8-48 kHz, mono or stereo) in LittleFS `/clips`; the page's Sounds tab converts whatever the browser can decode (MP3, M4A, WAV...) to 16 kHz mono first, with optional normalizing. The Control tab has a Sound card (clip, Play, Stop, volume). Shows play clips with `{"do":"sound","clip":"laugh"}`, and a show without a `length` waits for its sound to finish. Ending a show silences it. `tools/freddy-sound.py` (Python standard library; uses ffmpeg if present) streams a file or stdin live, uploads, plays and stops clips, and sets the volume. **Music (1.6.1):** `stream` takes `buffer_ms` (300 for speech, 1500 for music; it refills after running dry), the stream ends when its sender disconnects, and `freddy-sound.py --music` streams at 24 kHz. `tools/freddy-spotify.sh` runs librespot (an open-source Spotify Connect receiver, needs Premium) into it, so "Freddy" appears as a speaker in the Spotify app; a job for the always-on box. **Tested Dec 2026: Spotify refuses librespot the audio keys for Tom's account** (open upstream issue librespot#1649, newer accounts affected, no client-side fix), so it connects but every track skips. Alternatives if wanted later: a PipeWire null sink on the desktop streamed with `parec`, or AirPlay via shairport-sync's pipe output. (Bluetooth isn't an option: the ESP32-S3 has no classic Bluetooth.)

### Inputs

- **PIR** (ADC, GPIO9): motion = above 600 mV, debounced over 200 ms.
- **Trigger jack** (GPIO8, LOW = pressed): debounced over 30 ms.
- **Web/API trigger:** the same path as the jack.

## Safety (always on)

- **STOP** (page button, API, or `x` on serial): all motors brake, audio goes silent, the running show ends, elbows hold. Shoulders re-home on the next command.
- **Watchdog** (3 s): a hang resets the chip, and every motor pin drops at reset.
- **Boot:** nothing moves until WiFi is up and 2 s have passed. Then a gentle home sequence: elbows home, shoulders lower to the stall, eyes to center.
- **Limits:** elbow ranges clamped, shoulder run time and current capped, eye seek retries capped.
- **Brown-out guard:** if VMOT drops below 5.5 V for 200 ms (the adapter is struggling), stop the shoulders and report it.
- **Show cooldown** (setting, default 10 s) so the PIR can't machine-gun shows.
- **Kid-safe settings:** calibration, limits, WiFi and updates sit behind a PIN on the Settings page. The control page and show builder don't need it.

## Show engine

A show is a **timeline**: a list of steps, each at a time offset from the start, each one command. The engine starts every step whose time has come, so steps on different parts of Freddy overlap naturally. A show ends when its last step finishes or `length` is reached.

### Show format (JSON, one file per show in `/shows`)

```json
{
  "name": "Stock show",
  "length": 30.0,
  "steps": [
    { "t": 0.0,  "do": "eyes",     "sweep": true },
    { "t": 0.0,  "do": "leds",     "effect": "steady", "level": 80 },
    { "t": 0.5,  "do": "shoulder", "side": "R", "to": "up" },
    { "t": 2.0,  "do": "elbow",    "side": "R", "pos": 200, "ms": 1000 },
    { "t": 3.0,  "do": "sound",    "clip": "laugh.wav" },
    { "t": 9.0,  "do": "say",      "text": "Hello there", "voice": "creepy" },
    { "t": 24.0, "do": "leds",     "effect": "flicker" },
    { "t": 27.0, "do": "elbow",    "side": "R", "pos": -700, "ms": 1500 },
    { "t": 27.5, "do": "shoulder", "side": "R", "to": "down" },
    { "t": 29.0, "do": "eyes",     "to": 0 }
  ]
}
```

- `say` steps are rendered to a clip when the show is saved in the builder (see Voice), so a show never needs a phone or PC to run.
- **Every show starts from rest (1.10.0):** playing homes everything first and waits until the arms and eyes are there (at least 1.6 s if the elbows moved, since they don't report arriving), then starts the clock. `{"cmd":"show","name":"x","from":4.5}` starts part way in: after homing, each part is put where the steps before that point leave it (shoulders, elbows at a moderate speed, eyes, lights; a `home` step clears the earlier ones), sounds before that point are skipped, and the clock starts at 4.5 s. State has `show.prep` while getting ready. In the builder, tapping the time ruler sets the start point (a green line), and Save and play uses it.
- Every show ends with Freddy at rest: at the end the engine homes everything and restores the eye lights to what they were before (`"rest": false` skips that). `length` is optional; without it the show ends when the last step's moves are done.
- **Built (1.5.0):** files in LittleFS `/shows`, a demo show created on first boot, play from the Control tab's Shows card or the Shows tab (which has a JSON editor), `{"cmd":"show","name":"x"}` over the API. STOP or any manual move ends a running show and stops everything it started (1.5.1) and puts the eye lights back (1.5.2), then the manual move runs; a new fault during a show stops everything. `sound`/`say` steps are accepted and skipped until milestone 3.
- **The stock show** ships as `/shows/stock.json`. What it does (as watched, Dec 2026), with timings from the captures (`right_arm_run*.csv`, `left_shoulder.csv`, `head_show.csv`, `right_elbow_uart_9600.txt`):
  1. Eyes start sweeping and light up.
  2. The **right shoulder lifts** (about 4 s at ~43%) and the **right elbow comes all the way in** (the right hand holds the prop microphone up to Freddy's mouth; captured frame: go to 200 in 1000 ms).
  3. Once the right elbow is in, **the creepy voice plays** (the stock audio, recorded from the stock box as a clip).
  4. While the voice plays, the **left elbow waves**: all the way in and out a few times (left shoulder stays down).
  5. Both arms **go down together** (elbows home to −700, shoulders lower about 2 s at full); the LEDs flicker near the end; the eyes stop at center.
  The left elbow's wave positions and timing weren't captured; they're estimated from watching the show and tuned by eye.

### Triggers and modes

v1 trigger sources: the **web Play button** (the main one for now) and the **PIR** once it's wired up. The trigger jack is supported but nothing is plugged into it yet.

- **Mode:** `armed` (PIR and jack fire shows), `manual` (only the page does anything), `asleep` (nothing; LEDs off). Shown big on the control page.
- **Trigger mapping** (setting): PIR → a show or `random`; jack → a show; web button → any show.
- **While a show runs,** new triggers are ignored. Manual commands from the page stop the show first, so the page always wins.

## Voice (in the browser)

Freddy only plays clips and streams. The voice features run in the page and send audio.

- **Type to speak:** **eSpeak-ng compiled to WebAssembly** turns the text into audio in the browser (about 1–2 MB, served from Freddy's flash so it works offline). Its own pitch and speed settings plus a **WebAudio effects chain** make it scary. Presets: `creepy` (low pitch, slow, reverb), `robot` (ring modulator), `demon` (pitch down plus distortion). The result streams to Freddy, with a "save as clip" button.
- **Voice changer:** the phone's mic goes through the same effects and streams to Freddy. Expect about a quarter to half a second of lag, so it's walkie-talkie style.
  - **It only exists over HTTPS.** Browsers only allow the microphone on secure pages, and Freddy itself serves plain HTTP. So the page treats HTTPS as a feature flag: it checks `window.isSecureContext && navigator.mediaDevices?.getUserMedia`, and if that's false the voice changer **isn't shown at all** (no greyed-out button, no error). Everything else, type-to-speak included, works over plain HTTP.
  - **How HTTPS arrives:** an always-on box (Raspberry Pi, NAS or PC, still to come) runs **Caddy** in front of Freddy. Caddy gets a Let's Encrypt certificate for a name on the domain (for example `freddy.home.<domain>`) through the **DNS challenge**, so nothing is exposed to the internet, renews it automatically, and forwards everything (WebSockets included) to Freddy over HTTP. Point that name at the box's local IP, with a router DNS override if the router blocks public names that resolve to local addresses. Freddy's firmware doesn't change; the same page just gains the voice changer when it's opened through the HTTPS name.
  - **The redirect rule:** a request whose host ends in `.local` is redirected to Freddy's IP (mDNS lookups stall at random and make the controls lag). Any other host, either the IP itself or the HTTPS name through the proxy, is served as is; redirecting the proxy name would drop the browser back to HTTP.
- **Built (1.7.0):** eSpeak-NG from the npm package `@echogarden/espeak-ng-emscripten` (GPL-3.0), trimmed to English by `tools/voice/make_espeak_bundle.py` (24 MB of language data down to 0.86 MB; 677 KB gzipped for the JS and data together) and built into the firmware, served at `/espeak-ng.js` and `/espeak-ng.data` with an ETag, loaded only when first used. Voices: `creepy` ("Mr serious" variant, pitched down 0.85, reverb), `demon` ("Demonic", down 0.7, light distortion), `robot` ("UniRobot", 55 Hz ring modulator), `plain`. Pitch shifting slows speech, so eSpeak speaks faster to make up for it. The Control tab's **Say something** card: Say it (rendered in the browser, uploaded as the hidden clip `_say`, played), Hear it here, Save as sound. Show `say` steps are rendered when the show is saved from the Shows tab, to hidden clips `_say-<hash of voice and text>` that the steps reference. **Talk as Freddy** (HTTPS only, hidden otherwise): the mic through the same effects (minus reverb), a granular pitch shifter, resampled to 16 kHz and streamed with a 200 ms buffer.
- **Piper (1.8.0):** natural neural voices, now the default for type-to-speak and show lines. The page loads onnxruntime-web 1.20.1 from jsDelivr and the voice model from Hugging Face (`rhasspy/piper-voices`, about 63 MB per voice), once, keeping it in IndexedDB (which, unlike the Cache API and OPFS, works on a plain-http page). Phonemes come from the eSpeak bundle already on Freddy (IPA per clause, punctuation from the text, sentences synthesized separately), matching Piper's own phoneme ids apart from small eSpeak-version differences. Voices offered: Ryan (default), Joe, Norman, Alan, Northern English, and Classic robot (eSpeak, instant, offline). Pitch effects shorten Piper's `length_scale` the same way they speed up eSpeak. Show `say` steps take `"speaker"` (default `ryan`) and `"speed"` (0.5-1.5, default 1), both part of the clip's hash. The Say card has a Speed slider (1.8.1, remembered per device). "..." in the text is a half-second pause, each piece spoken separately (1.8.2; also keeps clause punctuation lined up). Uploaded sounds can go through the same effects (1.8.2: Sounds tab, Effect), e.g. a real laugh made creepy. Speed: for Piper it sets length_scale to speed^-1.5, because length_scale stretches speech less than in proportion (x2 gives about x1.55, same in Piper itself). Measured in a desktop browser: first use about 6 s including the download, after that about 1.5 s to load and 0.6-0.9 s per line. Needs internet the first time each voice is used (and the first time onnxruntime loads).
- **Later, on the PC:** natural voices with **Piper** (a local, free text-to-speech engine) and the same effects, sent through the API's audio stream. Nothing changes on Freddy.

## API

One WebSocket at `/api` carries JSON text messages both ways, plus binary frames for audio. The web pages use the same API, so the PC gets everything the page can do.

**Commands in** (each gets an `ack` or an `error` with its `id`):

```json
{"id": 7, "cmd": "shoulder", "side": "L", "to": "up"}
{"id": 8, "cmd": "elbow", "side": "R", "pos": 200, "ms": 1000}
{"id": 9, "cmd": "eyes", "to": -50}
{"id": 10, "cmd": "leds", "effect": "flicker", "level": 100}
{"id": 11, "cmd": "sound", "clip": "laugh"}
{"id": 16, "cmd": "sound", "stop": true}
{"id": 17, "cmd": "volume", "level": 70}
{"id": 12, "cmd": "show", "name": "stock"}
{"id": 13, "cmd": "mode", "mode": "armed"}
{"id": 14, "cmd": "stop"}
{"id": 15, "cmd": "stream", "rate": 16000}
```

After `stream`, binary frames are PCM until `{"cmd": "stream_end"}`.

**State out** (pushed on change only):

```json
{"evt": "state", "mode": "armed", "show": null,
 "shoulders": {"L": {"pos": 0.0, "moving": false, "amps": 0.0}, "R": {...}},
 "elbows": {"L": -700, "R": -700}, "eyes": {"pos": 0, "cal": true},
 "leds": {"effect": "off"}, "audio": "idle", "vmot": 7.2}
{"evt": "trigger", "source": "pir"}
{"evt": "fault", "what": "shoulder_R", "why": "current"}
```

**HTTP:** shows (1.5.0): `GET /shows` (list), `GET /show?name=x`, `POST /show?name=x` (body: the show JSON, validated before saving), `DELETE /show?name=x`. Clips (1.6.0): `GET /clips` (list and free space), `GET /clip?name=x` (the WAV), `POST /clip?name=x` (body: a WAV), `DELETE /clip?name=x`. `POST /update` (firmware, PIN-protected), `GET /` (page, with the freddy.local → IP redirect).

**Auth:** home network only. The API has an optional token (a setting) for when the PC side arrives. Settings and updates need the PIN.

## Web pages

**Devices:** an iPad (Safari) and a PC. The pages are laid out for an iPad first (touch targets, landscape and portrait), and work on a PC. Safari rules designed in from the start: browser audio (voice previews, mic) only starts after a tap, so the voice panels begin with a "Tap to enable sound" step; no hover-only controls.

One page with tabs, in plain JavaScript over the same `/api` WebSocket the PC uses (rather than Turbo, as `freddy_head_web` did: one protocol for page and PC). State is pushed only when it changes. No CDN, so it works with no internet. Built in milestone 1: Control, Status, and Settings (tuning, eye calibration, PIN, firmware upload).

1. **Control** (the default, built for a phone and a kid): a big mode switch; STOP; arm up/down for each side; elbow sliders; five eye buttons; LED effects; a sound board of clip buttons; a "say something" box; and a list of shows with Play buttons.
2. **Show builder:** a timeline with one lane per part (left arm, right arm, eyes, LEDs, sound). Tap to add a step, drag to move it, then Play to preview on Freddy and Save. "Record" mode is a later extra: drive Freddy live and keep what you did.
   **Built (1.9.0)** on the Shows tab: lanes for each arm's up/down, each elbow, eyes, eye lights, sound & voice, and "everything" (home). Blocks are as wide as the move takes (raise 3.7/4.4 s, elbow by its speed, clips by their length, spoken lines estimated until saved). Tap a lane to add a step at that time, drag to move (0.1 s steps), tap to edit: an editor below the timeline with the step's settings (elbow position slider within the limits and a speed, eye look/sweep, light effect and brightness, say/sound/stop with voice, speaker and speed), its time, Try it now (sends just that step to Freddy), Copy, Delete. Zoom with - and +. Save and play; a playhead follows the show on Freddy. "Edit as JSON" shows the same file, and pasted JSON can be applied back. The file format didn't change.
3. **Sounds:** upload WAV clips (converted to 16 kHz mono in the browser on upload), play, rename, delete; the type-to-speak and voice changer panels; a storage meter.
4. **Settings (PIN):** triggers, cooldown, volume, the shoulder lift time and duty plus a "find home" test, eye calibration, elbow ranges, WiFi, firmware update.
5. **Status:** live readings (VMOT, currents, inputs, the angle sensor, faults) and a log.

## Network

- **No DHCP reservation** on the router, so Freddy's IP can change. Nothing depends on a fixed IP: the `.local` redirect uses whatever the current IP is, the Status page and the serial monitor show it, and bookmarks should use `freddy.local` (which then redirects).
- **The future HTTPS box** proxies to `freddy.local`, not an IP (Caddy on Linux resolves `.local` names with Avahi), so an IP change doesn't break it. If that proves unreliable, Freddy can also announce its IP to the box.

## Storage

16 MB flash, with a custom partition table:

| Partition | Size | Holds |
| --- | --- | --- |
| app0 / app1 | 3 MB each | firmware, A/B for OTA updates |
| LittleFS | ~9.9 MB | `/shows`, `/clips`, `/web` (eSpeak WASM, page assets), `settings.json` |

At 16 kHz mono 16-bit, clips use 32 KB per second, so about **4 minutes of audio** fit after the web assets. If that's tight, IMA-ADPCM (4:1) is a later option.

## Code layout

Arduino IDE / arduino-cli, ESP32 core 3.x, one sketch with one file per module:

```
firmware/freddy/
  freddy.ino          setup/loop, wiring the modules together
  pins.h              from freddy_pcb_pins.h (generated)
  shoulders.{h,cpp}   elbows.{h,cpp}   eyes.{h,cpp}   leds.{h,cpp}
  audio.{h,cpp}       inputs.{h,cpp}   safety.{h,cpp}
  show.{h,cpp}        api.{h,cpp}      web.{h,cpp}     store.{h,cpp}
  page_*.h            pages (or served from LittleFS /web)
  secrets.h           WiFi (git-ignored)
```

Libraries: ESPAsyncWebServer and AsyncTCP (already in use), ArduinoJson, LittleFS, ESP_I2S. The browser side uses eSpeak-ng (WASM) and Turbo.

## Milestones

Each ends with something that works on Freddy.

| # | Milestone | Done when |
| --- | --- | --- |
| 1 | **Core and live control:** drivers, safety, API, Control and Status pages, OTA | Every part moves from a phone; STOP works mid-move; a firmware update installs over WiFi. **Done (Dec 19, 2026, firmware 1.4.0)** |
| 2a | **Show engine:** JSON shows, play/stop from the page and the API, a Shows tab to write and edit them | A hand-written show plays from the Play button and ends at rest. Built in firmware 1.5.0 |
| 2b | **The stock show, captured** ([how](stock-show-capture.md); capture sketch written Dec 23, with Freddy's real arms on the spare box so it sees its shoulder switches): a harness Arduino on the spare stock box triggers the show and logs every output (elbow frames, shoulder and eye motor direction, LED PWM, a speaker envelope); a script turns the log into `stock.json`, and the audio is recorded from the speaker output | The recreated stock show plays from the Play button |
| 2c | **Triggers and modes:** PIR, the jack, armed/manual/asleep | The PIR fires the stock show |
| 3 | **Sound:** clips, the stream endpoint, sound steps in shows | A show plays a clip at the right moment; a PC script can stream audio. Built in firmware 1.6.0 |
| 4 | **Voice:** type-to-speak with presets, save as clip; the voice changer, shown only over HTTPS | Your son types a line and Freddy says it creepily; through the HTTPS name, he talks and Freddy speaks. Built in firmware 1.7.0 (the voice changer waits for HTTPS) |
| 5 | **Show builder** | A new show made entirely on a phone plays from the PIR. Built in firmware 1.9.0 (plays from the Play button; the PIR is milestone 2c) |
| 6 | **PC side** (whenever): AI reactions, Piper voices, camera | — |

v1 is milestones 1 and 2.

## Open questions

1. **The HTTPS box:** decided (Caddy with a Let's Encrypt DNS-challenge certificate on an always-on box). Until the box exists, the voice changer simply doesn't appear.
2. **Shoulder "up" on rev A:** answered in milestone 1. Timed lifts weren't reliable (lifting current is near stall, so the top can't be sensed by current), so rev A got the limit-switch bodge: the top switch is the real top, and the home switch (which closes above the bottom) slows the lower before contact.
3. **PIR placement:** the stock PIR only reaches ~1.3 V on motion. Check the false-trigger rate in the real spot before trusting `armed` mode overnight.
4. **Quiet hours:** should `asleep` switch on automatically at night (from the time over WiFi)?
