# Freddy's API

Everything the web page does goes through this API, so a program on a PC, like an AI that talks to people, can do all of it too. This is the reference, written from the firmware source (`firmware/freddy`, version 1.10). The source of truth is `api.cpp`, `web.cpp`, `audio.cpp` and `show.cpp`.

Building an AI controller? Start with the [handoff guide](ai-controller-guide.md).

## At a glance

- **One WebSocket** at `ws://<freddy-ip>/api` carries commands (JSON) in, and state, log and replies (JSON) out. Live audio goes up the same socket as binary frames.
- **Plain HTTP** handles files: sound clips and shows (upload, list, delete) and firmware updates.
- **No authentication for moving Freddy.** A PIN is needed only for settings, calibration and firmware updates. It's meant for a home network; don't expose it to the internet.
- **The firmware enforces the safety rules**, not the client. Elbow positions are clamped to their limits, and shoulders stop on their switches, on contact or at a 2.5 A trip. STOP always wins. A buggy AI can make Freddy look silly, but it can't drive him past his limits.

Use the IP address, not `freddy.local`: `.local` lookups stall at random. The IP is in the state (`ip`), and in the serial log at boot.

## Connecting

```
ws://192.168.86.54/api
```

- On connect, Freddy sends the full state and the whole log (the last 40 lines).
- After that, **state** is pushed whenever anything changes, checked every 100 ms. Log lines are pushed as they happen.
- Several clients can be connected at once: the page on the laptop and your AI program, for example. They all see the same state, and any of them can command Freddy.

### Sending commands

- One JSON object per **text** frame, at most **383 bytes**. Longer messages are cut off.
- Add an `"id"` to match the reply: `{"evt":"ack","id":7}`, or `{"evt":"error","id":7,"msg":"..."}`. Some acks carry a `msg` (`"streaming"`, `"unlocked"`).
- Commands go into a queue of 8 and run in order. If the queue is full you get `{"evt":"error","msg":"busy"}`. Keep it to roughly 10 commands a second, and don't resend while waiting.
- An ack means the command was **accepted and started**, not that the move finished. To know when a move is done, watch the state (see [Knowing when things finish](#knowing-when-things-finish)).

## Commands

### Movement

| Command | Parameters | What it does, and how long it takes |
| --- | --- | --- |
| `{"cmd":"shoulder","side":"R","to":"up"}` | `side`: `R`, `L` or `both` (Freddy's right and left). `to`: `up`, `down`, `home`, `stop`, or a number 0–1 | Raises or lowers the whole arm. `up` drives to the top switch: about **3.7 s** for the right arm and **4.4 s** for the left. `down` lowers to rest in about **2.8 s**, slowing near the bottom. A number is a fraction of the way up, estimated from timing (`0.5` is about halfway). `home` finds the bottom gently. `stop` brakes where it is. If the arm's position is unknown (after a fault or a boot), it homes first, then goes. |
| `{"cmd":"elbow","side":"L","pos":-200,"ms":600}` | `side`: `R`, `L` or `both`. `pos`: the elbow position, clamped to that elbow's limits. `ms`: how long the move takes, 200–5000 (optional) | Moves the forearm. **Low numbers are "out"** (the arm straight; home), **high numbers are "in"** (the forearm bent toward the body). Default limits: right −700…290, left −690…−120, adjustable in Settings. The state has each elbow's `min` and `max`, so read them rather than hard-coding. Without `ms`, the duration is about 1.6 ms per unit moved (0.4–2 s). There's no feedback: it's done after `ms`. |
| `{"cmd":"eyes","to":-50}` | `to`: −100…100 | Points the eyes: −100 is full one way, 0 center, 100 full the other way (as you face him, if *Eyes swap* in Settings is right). The page uses −100, −50, 0, 50, 100. **The eye mechanism only turns one way** (a cam), so a move can take a fraction of a second or several seconds, depending on how far round it has to go. Needs the eyes calibrated. |
| `{"cmd":"eyes","sweep":true}` | `sweep`: `true` or `false` | Sweeps the eyes back and forth continuously. Stopping returns them to center. A sweep stops by itself after 2 minutes. |
| `{"cmd":"leds","effect":"flicker","level":80}` | `effect`: `off`, `steady`, `breathe`, `flicker` or `stock_flicker` (the stock box's strobe). `level`: 0–100 (optional) | The eye lights. Instant. |
| `{"cmd":"home"}` | | Everything to rest: elbows out, arms down, eyes to center. The lights are left alone. |
| `{"cmd":"stop"}` | | **Emergency stop:** brakes the shoulders, stops the eyes, stops any sound and any show, and the elbows hold. |

### Sound

| Command | Parameters | What it does |
| --- | --- | --- |
| `{"cmd":"sound","clip":"laugh"}` | `clip`: the name of a saved clip (`.wav` optional) | Plays a saved clip. Refused while a live stream is playing. |
| `{"cmd":"sound","stop":true}` | | Stops whatever is playing. |
| `{"cmd":"volume","level":70}` | `level`: 0–100 | Speaker volume. Saved, so it survives a reboot. The curve is squared, so 50 is a quarter of the loudness of 100. |
| `{"cmd":"stream","rate":16000,"buffer_ms":300}` | `rate`: 8000–48000. `buffer_ms`: 100–3000 (default 300) | Starts a **live stream**. See [Speaking](#speaking-live-audio). |
| `{"cmd":"stream_end"}` | | The stream is over: it plays out what's buffered, then stops. |

### Shows

| Command | Parameters | What it does |
| --- | --- | --- |
| `{"cmd":"show","name":"demo","from":0}` | `name`: a saved show. `from`: seconds (optional) | Plays a saved show. It homes everything first and waits until the parts are there (the state shows `show.prep: true` while it does), then plays. With `from`, it starts part way in. Refused if a show is already playing. |

**Any movement or sound command ends a running show**, and stops everything the show had started, before running. A program that also drives Freddy directly should wait for `show` to go back to `null` before sending commands, unless it means to interrupt.

### Housekeeping

| Command | What it does |
| --- | --- |
| `{"cmd":"clear_faults"}` | Clears the fault list. |
| `{"cmd":"unlock","pin":"1987"}` | Unlocks the PIN-protected commands below for **this connection** only. |
| `{"cmd":"settings"}` | Replies with `{"evt":"settings","defs":[{"key","label","group","value","min","max","step"},...]}`. |
| `{"cmd":"set","key":"volume","value":60}` | Changes a setting (saved). Use the keys from `settings`. |
| `{"cmd":"settings_reset"}`, `{"cmd":"pin","new":"..."}`, `{"cmd":"eyes_calibrate"}`, `{"cmd":"eyes_swap"}`, `{"cmd":"arm_calibrate","side":"R"}` | Calibration and setup, as on the Settings tab. Not for an AI to call. |

## State

Pushed as one JSON object whenever anything changes:

```json
{
  "evt": "state", "ver": "1.10.0", "booted": true,
  "audio": {"now": "stream", "vol": 60},
  "show": {"name": "demo", "t": 3.5, "len": 11.0, "prep": false},
  "vmot": 7.2, "ip": "192.168.86.54", "rssi": -45,
  "shoulders": {
    "R": {"pos": 1.0, "homed": true, "phase": "idle", "amps": 0.0, "peak": 2.1, "swHome": false, "swTop": true},
    "L": {"pos": 0.0, "homed": true, "phase": "idle", "amps": 0.0, "peak": 0.0, "swHome": true, "swTop": false}
  },
  "elbows": {"R": {"pos": 290, "min": -700, "max": 290}, "L": {"pos": -690, "min": -690, "max": -120}},
  "eyes": {"sensor": true, "magnet": true, "cal": true, "pct": 0, "angle": 199.5, "phase": "idle"},
  "leds": {"effect": "steady", "level": 80},
  "inputs": {"pir": false, "pirMv": 0, "trig": false},
  "faults": [{"what": "right shoulder", "why": "over current (2.70 A)"}]
}
```

| Field | Meaning |
| --- | --- |
| `booted` | False for the first seconds after power-up, until boot homing is done. Wait for it. |
| `audio.now` | `""` when silent, a clip's name, or `"stream"`. `audio.vol` is the volume. |
| `show` | `null`, or the playing show: `t` seconds in, `len` total, `prep` true while getting into position. |
| `vmot` | The motor supply in volts (about 7.2 at rest). The shoulders stop if it sags below 4.5 V. |
| `shoulders.X.pos` | 0 = down, 1 = up (an estimate, corrected at the switches). `homed` = the position is known. `phase`: `idle`, `homing`, `lifting`, `lowering`, `approach` (the slow final part of lowering) or `calibrating`. `amps`/`peak` = motor current now and the peak of the last move. `swHome`/`swTop` = the limit switches (present when they're enabled). |
| `elbows.X` | `pos` = the last commanded position (there's no sensor), and `min`/`max` = the limits. |
| `eyes` | `pct` = where they point (−100…100), `phase`: `idle`, `seeking`, `sweeping` or `calibrating`. `cal` = calibrated, and `sensor`/`magnet` = the angle sensor is working. |
| `leds` | The current effect and level. |
| `inputs` | `pir` = motion (the PIR isn't wired up yet), `trig` = the trigger jack is pressed. Either could start a conversation. |
| `faults` | Current faults. A fault doesn't block commands, but a shoulder fault usually means that arm re-homes on its next move. |

### Knowing when things finish

- **Shoulders:** `phase` returns to `idle`.
- **Eyes:** `phase` returns to `idle` (or stays `sweeping`).
- **Sound:** `audio.now` returns to `""`.
- **Shows:** `show` returns to `null`.
- **Elbows:** no feedback. Assume done after the `ms` you asked for.

### Log

`{"evt":"log","lines":[{"seq":12,"ms":5230,"fault":false,"text":"right shoulder: at the top switch, 3.24 s into the raise"},...]}`. Human-readable, for debugging and display. Don't parse it to drive behavior; use the state.

## Speaking: live audio

This is what a conversational AI needs: text-to-speech on the PC, with the audio streamed to Freddy's speaker as it's generated.

1. Send `{"cmd":"stream","rate":16000,"buffer_ms":300}` and wait for the ack (`"msg":"streaming"`).
2. Send the audio as **binary** WebSocket frames: **16-bit signed, little-endian, mono PCM** at the rate you gave. Any frame size works (odd byte counts too), but 20–100 ms per frame is sensible.
3. **Send in real time**, slightly ahead. Freddy starts playing once `buffer_ms` of audio has arrived, and he holds at most 256 KB (8 s at 16 kHz). Anything sent too far ahead is **dropped** (the log says how much). The simple rule is to stay no more than `buffer_ms` + 200 ms ahead of real time. `tools/freddy-sound.py` does exactly this.
4. Send `{"cmd":"stream_end"}` when the utterance is done. He plays out the buffer, then `audio.now` goes back to `""`.

Behavior worth knowing:
- If the buffer runs dry (a network hiccup, or the TTS is slower than real time), he goes quiet until another `buffer_ms` has arrived, rather than stuttering.
- A stream also ends on its own after 1 s with no data, or when the connection that sent it closes.
- A stream cuts off any clip that's playing. STOP, or a manual sound command, ends the stream. If you keep sending after that, the audio is ignored until you send `stream` again.
- **Latency** is about `buffer_ms` plus the network, so 300 ms is a good default for conversation. 150–200 ms works on a solid WiFi link. Music wants 1000–1500 ms.
- The speaker is small. 16 kHz is plenty for a voice, and sounds the same as 24 kHz through it.
- Volume is a setting (`volume`). Normalize your TTS output to near full scale and use the volume to set loudness.

For things he says over and over (a greeting, a laugh), upload a clip once and play it by name. It starts instantly, with no stream setup.

## HTTP endpoints

| Method and path | Body or parameters | Reply |
| --- | --- | --- |
| `GET /clips` | | `{"free":bytes,"total":bytes,"clips":[{"name","seconds","bytes"}]}`. Names starting with `_` are spoken show lines made by the page. |
| `POST /clip?name=greeting` | A **16-bit PCM WAV** (8–48 kHz, mono or stereo); the name is 1–24 of `a-z 0-9 _ -`. Send it as `Content-Type: audio/wav` | `saved`, or 400 with the reason (bad WAV, no space). Check `free` in `GET /clips` for the space left (16 kHz mono uses about 1.9 MB a minute). |
| `GET /clip?name=greeting` | | The WAV |
| `DELETE /clip?name=greeting` | | `deleted` |
| `GET /shows` | | `[{"name","title","length","steps"}]` |
| `GET /show?name=demo` / `POST /show?name=demo` / `DELETE /show?name=demo` | POST body: the show JSON (max 32 KB, validated before saving) | The show, `saved` / 400 with the reason, or `deleted` |
| `POST /update` | The firmware `.bin`, with the PIN in an `X-PIN` header | Installs it and restarts |

### Show format (for canned gestures)

```json
{"name": "Wave hello", "steps": [
  {"t": 0.0, "do": "shoulder", "side": "L", "to": "up"},
  {"t": 2.5, "do": "elbow", "side": "L", "pos": -200, "ms": 500},
  {"t": 3.1, "do": "elbow", "side": "L", "pos": -600, "ms": 500},
  {"t": 3.7, "do": "elbow", "side": "L", "pos": -200, "ms": 500},
  {"t": 4.3, "do": "elbow", "side": "L", "pos": -600, "ms": 500},
  {"t": 5.0, "do": "shoulder", "side": "L", "to": "down"}
]}
```

Each step is a command (`do` instead of `cmd`) at `t` seconds: `shoulder`, `elbow`, `eyes`, `leds`, `sound`, `home`. `say` steps exist too, but the page's show builder renders them, so an API client should use clips. Options: `"length"` (seconds), and `"rest": false` to skip homing everything at the end.

Shows always **home everything before starting**, which takes a moment if Freddy isn't at rest, and **home at the end**. That suits a performance, but for gestures in the middle of a conversation it's usually better to send the commands directly from your program, on your own timer.

## Building a conversational controller: practical notes

**What Freddy can and can't do.** He has two arms (shoulder up and down, elbow in and out), eyes that look left, center or right, eye lights, and a speaker. He has **no microphone, no camera and no jaw or head movement**, so listening and seeing happen on the PC (a USB camera, a microphone) and only the output goes to Freddy. The board has a PIR motion input and a trigger jack, which appear in the state, but the PIR isn't wired up yet.

**Gestures that read well:**
- **Talking:** the eye lights on `flicker` while `audio.now == "stream"`, back to `steady` after. Small elbow moves on one arm every second or two.
- **Wave:** left arm up, then the left elbow in and out two or three times (`-200` ↔ `-600`, 400–600 ms each).
- **Hold up the microphone:** right arm up, right elbow fully in (the right hand holds the prop mic).
- **Look at someone:** `eyes.to` toward them. Remember the eyes are slow and turn one way only, so don't flick them back and forth.
- **Idle:** `leds` on `breathe`, an eye sweep, or nothing.

**Pacing:**
- Shoulders are slow (3–4 s up, about 3 s down) and the motors work hard lifting, so raise and lower an arm a few times a minute at most, not continuously. Elbows and lights are cheap.
- Don't send a new shoulder command while the last one is still `lifting` or `lowering`, unless you mean to interrupt it. Same for the eyes while they're `seeking`.
- Don't run commands from a show and from your program at the same time: the program's commands will end the show.

**Safety:** keep a STOP within reach in your program as well. The firmware's limits make a runaway program safe for Freddy, but people near a moving 6′6″ animatronic still deserve a big off switch.

**A minimal client** (Python, using the `websockets` package):

```python
import asyncio, json, websockets

async def main():
    async with websockets.connect("ws://192.168.86.54/api") as ws:
        state = {}
        async def listen():
            async for m in ws:
                if isinstance(m, str):
                    e = json.loads(m)
                    if e.get("evt") == "state": state.update(e)
        asyncio.create_task(listen())

        await ws.send(json.dumps({"cmd": "leds", "effect": "steady", "level": 80}))
        await ws.send(json.dumps({"cmd": "shoulder", "side": "L", "to": "up"}))
        await asyncio.sleep(0.3)
        while state["shoulders"]["L"]["phase"] != "idle":     # wait for the raise to finish
            await asyncio.sleep(0.1)
        for pos in (-200, -600, -200, -600):                  # wave
            await ws.send(json.dumps({"cmd": "elbow", "side": "L", "pos": pos, "ms": 500}))
            await asyncio.sleep(0.6)
        await ws.send(json.dumps({"cmd": "home"}))

asyncio.run(main())
```

For streaming speech, `tools/freddy-sound.py` (standard library only) has a working WebSocket client and the real-time pacing loop. Its `stream()` function is the part to copy: feed it your TTS engine's PCM instead of a file.
