# Building an AI controller for Freddy: handoff guide

This is for the developer (human or AI) building the software that lets Freddy hold conversations with people. It's self-contained: you shouldn't need to read the firmware. The full API reference is [api.md](api.md); this guide covers what you need, plus how to build on it.

## 1. What you're controlling

Freddy is a 6′6″ Spirit Halloween Freddy Fazbear animatronic. His stock control box was replaced with an ESP32-S3 board running custom firmware, which exposes everything over WiFi.

| Part | What it can do | Speed |
| --- | --- | --- |
| Shoulders (L, R) | Raise or lower the whole arm, or stop part way | Slow: about 3.7 s (R) / 4.4 s (L) up, about 2.8 s down |
| Elbows (L, R) | Bend the forearm to any position between its limits | Fast: 0.2–5 s, your choice |
| Eyes | Look left, center or right (−100…100), or sweep | Slow and uneven: they turn one way only, so a move can take a few seconds |
| Eye lights | off, steady, breathe, flicker, stock_flicker; brightness 0–100 | Instant |
| Speaker | Play a saved clip, or a live audio stream (your TTS) | Clips instant; a stream starts after about 300 ms of buffering |

The right hand holds a prop microphone, and Freddy is "Left" and "Right" from **his** point of view.

**Freddy has no microphone, no camera, no jaw and no head movement.** Everything about hearing and seeing happens on your machine (a USB camera and mic). Freddy is output only: a speaker and some gestures. The board has a motion sensor input and a trigger jack, which show up in the state, but the motion sensor isn't wired yet.

## 2. Architecture

```
 camera + mic ──► [ your controller (PC) ] ──WebSocket──► Freddy (ESP32)
                   speech-to-text                         motors, lights,
                   conversation (Claude API)              speaker
                   text-to-speech ── PCM audio ─────────►
                   gesture planner ── JSON commands ────►
                            ◄────────────── state pushes
```

Split it into layers, so the conversation side never touches raw motor commands:

1. **`FreddyClient`**: the one WebSocket connection. It sends commands, matches replies by `id`, keeps the latest state and streams audio. Nothing above this layer knows the protocol.
2. **Gestures**: named, tested motions (`wave`, `point_mic`, `look(direction)`, `talking_lights(on)`, `rest`). Each one owns its own timing and respects the pacing rules in section 6.
3. **The agent**: the LLM. Give it gestures as tools, never raw `elbow pos=-200` commands. It's bad at timing and limits, and good at "wave at the kid who just walked up".
4. **The speech pipeline**: STT in, TTS out, streamed to Freddy as it's generated.

## 3. Connecting and the protocol

- Connect to `ws://<freddy-ip>/api`. Use the **IP address**: `freddy.local` (mDNS) works but stalls at random. Make the address configurable. The current state's `ip` field reports it.
- No auth is needed for movement or sound. A PIN unlocks only settings and calibration, which a controller shouldn't touch.
- On connect, Freddy sends the full state and recent log lines. After that, **state is pushed whenever anything changes**, checked every 100 ms (at most 10 a second). Other clients (the web page on a laptop) may be connected at the same time and can command him too, so always trust the pushed state over your own idea of it.
- **Commands:** one JSON object per WebSocket **text** frame, **at most 383 bytes**.
- **Replies:** add `"id"` to each command and you get back `{"evt":"ack","id":N}` or `{"evt":"error","id":N,"msg":"..."}`. Some acks carry a `msg` (`"streaming"`).
- **An ack means started, not finished.** See section 5 for completion.
- **Back-pressure:** commands go into a queue of 8. If it's full you get `{"evt":"error","msg":"busy"}` (no `id`). Keep to a few commands a second; never fire-and-forget in a loop.
- **Binary frames** are always audio for the live stream (section 7).
- **Reconnect:** WiFi drops happen. Reconnect with backoff and re-read state; Freddy keeps running on his own. If you were streaming, the stream ends when your connection closes.

## 4. Commands you'll use

```jsonc
{"cmd":"shoulder","side":"L","to":"up"}            // side: L, R, both. to: up, down, home, stop, or 0..1
{"cmd":"elbow","side":"R","pos":200,"ms":600}      // pos clamped to that elbow's min..max; ms 200..5000 (optional)
{"cmd":"eyes","to":-100}                            // -100..100 (the web page uses -100, -50, 0, 50, 100)
{"cmd":"eyes","sweep":true}                         // false stops and recenters; stops itself after 2 min
{"cmd":"leds","effect":"flicker","level":90}        // off, steady, breathe, flicker, stock_flicker; level 0..100
{"cmd":"home"}                                      // elbows out, arms down, eyes center (lights unchanged)
{"cmd":"stop"}                                      // everything stops: motors brake, sound and shows end
{"cmd":"sound","clip":"laugh"}                      // play a saved clip
{"cmd":"sound","stop":true}
{"cmd":"volume","level":70}                         // 0..100, saved; squared curve (50 = a quarter of 100)
{"cmd":"stream","rate":16000,"buffer_ms":300}       // then binary PCM, then:
{"cmd":"stream_end"}
{"cmd":"show","name":"demo"}                        // play a saved show (homes first)
{"cmd":"clear_faults"}
```

**Elbow positions** are in motor units, not degrees. **Low = out** (arm straight; this is home), **high = in** (forearm bent toward the body). Default limits are right −700…290 and left −690…−120, but they're settings: **read `elbows.R.min/max` and `elbows.L.min/max` from the state** and work in fractions of that range. The firmware clamps anything outside it, so you can't damage anything, but out-of-range values just pin at the limit.

Errors you might see: `"side must be L, R or both"`, `"pos missing"`, `"eyes needs to or sweep"`, `"unknown effect"`, `"a stream is playing"` (clips are refused during a stream), `"a show is already playing"`, `"still starting up"`, `"unknown command"`, `"not JSON"`, `"busy"`.

## 5. State: what to watch

```jsonc
{
  "evt": "state", "ver": "1.10.0",
  "booted": true,                      // false for a few seconds after power-up: wait for true
  "audio": {"now": "stream", "vol": 60},   // "" silent, a clip name, or "stream"
  "show": null,                        // or {"name","t","len","prep"} while a show plays
  "vmot": 7.2,                         // motor supply, volts
  "ip": "192.168.86.54", "rssi": -45,
  "shoulders": {"R": {"pos": 1.0, "homed": true, "phase": "idle", "amps": 0.0, "peak": 2.1, "swHome": false, "swTop": true},
                "L": {"pos": 0.0, "homed": true, "phase": "idle", "amps": 0.0, "peak": 0.0, "swHome": true, "swTop": false}},
  "elbows": {"R": {"pos": 290, "min": -700, "max": 290}, "L": {"pos": -690, "min": -690, "max": -120}},
  "eyes": {"sensor": true, "magnet": true, "cal": true, "pct": 0, "angle": 199.5, "phase": "idle"},
  "leds": {"effect": "steady", "level": 80},
  "inputs": {"pir": false, "pirMv": 0, "trig": false},
  "faults": []                         // [{"what","why"}]
}
```

How to tell that something has finished:

| Part | Done when |
| --- | --- |
| Shoulder | `shoulders.X.phase` is back to `idle` (phases: idle, homing, lifting, lowering, approach, calibrating) |
| Eyes | `eyes.phase` is back to `idle` (phases: idle, seeking, sweeping, calibrating) |
| Elbow | No feedback: assume done after the `ms` you asked for, plus about 50 ms |
| Sound | `audio.now` is back to `""` |
| Show | `show` is back to `null` |

Other state worth using: `faults` (log them, maybe stop gesturing that arm), `eyes.cal` (if false, eye commands fail, so skip eye gestures), `inputs.trig` (a button someone can press to start a conversation), `booted`.

Log events (`{"evt":"log","lines":[{"seq","ms","fault","text"}]}`) are human-readable. Show them in a debug view, but don't parse them for logic.

## 6. Rules your gesture layer must follow

1. **Any movement or sound command ends a running show**, and stops what the show started. Don't mix shows with live control: wait for `show == null`, or deliberately interrupt.
2. **Shoulders are slow, heavy and the motors work hard lifting.** Raise or lower an arm a handful of times a minute at most. Don't toggle up and down rapidly, and don't send a new shoulder command while that arm is `lifting` or `lowering` unless you mean to interrupt. If `homed` is false, the next move homes first and takes longer.
3. **The eyes turn one way only** (a cam). "Look right, then left, then right" can take many seconds. Pick a direction and hold it; don't use the eyes for fast darting.
4. **The elbows are the cheap, expressive part.** Use them for talking gestures, with moves of 300–800 ms.
5. **Lights are free.** Flicker while speaking is the best "he's talking" cue available, since there's no jaw.
6. **Keep a STOP in your UI and send `{"cmd":"stop"}` on shutdown or crash.** The firmware enforces limits, but the people near a moving animatronic deserve a big off switch.
7. **Don't fight other clients.** If the state changes in a way you didn't cause (someone on the web page), back off.

## 7. Speaking: streaming TTS audio

1. Send `{"cmd":"stream","rate":16000,"buffer_ms":300}` and wait for the ack with `"msg":"streaming"`.
2. Send audio as **binary** frames: **16-bit signed little-endian mono PCM** at that rate. Use 20–100 ms per frame (60 ms works well).
3. **Pace it in real time.** Never get more than `buffer_ms + 200` ms ahead of real time. Freddy's buffer is 256 KB (8 s at 16 kHz), and audio arriving beyond it is **dropped**. If you fall behind (TTS slower than real time), don't burst to catch up; reset your clock.
4. Send `{"cmd":"stream_end"}` after the last chunk. He plays out what's buffered, then `audio.now` goes back to `""`, which is your "finished speaking" signal.

Details:
- He starts playing once `buffer_ms` of audio has arrived. If the buffer runs dry, he goes quiet until it refills (no stutter). The stream ends on its own after 1 s without data, or when your connection closes.
- STOP, a clip, or someone else's sound command ends your stream. After that, binary frames are ignored until you send `stream` again. You can detect this when `audio.now` stops being `"stream"` while you're still sending.
- To **interrupt Freddy** (barge-in, or the person walked away), send `{"cmd":"sound","stop":true}`.
- Resample your TTS output to 16 kHz mono (the speaker is small; more is wasted). Normalize to near full scale and use `volume` to set loudness.
- Latency is about `buffer_ms` plus the network. 300 ms is the safe default; 150–200 ms on a solid link.
- **Clips:** for stock phrases (a greeting, a laugh, a "hmm" to cover thinking time), upload WAVs once with `POST /clip?name=<name>` (16-bit PCM WAV, name 1–24 of `a-z 0-9 _ -`) and play them with `{"cmd":"sound","clip":"<name>"}`. They start instantly. `GET /clips` lists them, with `free` space.

The repo's `tools/freddy-sound.py` (standard library only) has a working implementation of exactly this pacing loop, in `stream()`.

## 8. Reference client (Python, asyncio)

A starting point, using the `websockets` package. It covers command ids, state tracking, waiting for completion and paced streaming.

```python
import asyncio, itertools, json, time
import websockets

class FreddyError(Exception):
    pass

class FreddyClient:
    def __init__(self, host):
        self.url = f"ws://{host}/api"
        self.state = {}
        self._ids = itertools.count(1)
        self._pending = {}
        self._state_changed = asyncio.Event()

    async def connect(self):
        self.ws = await websockets.connect(self.url, max_size=None)
        self._reader = asyncio.create_task(self._read())
        await self.wait_for(lambda s: s.get("booted"), timeout=30)

    async def _read(self):
        async for m in self.ws:
            if not isinstance(m, str):
                continue
            e = json.loads(m)
            evt = e.get("evt")
            if evt == "state":
                self.state = e
                self._state_changed.set()
            elif evt in ("ack", "error") and e.get("id") in self._pending:
                self._pending.pop(e["id"]).set_result(e)
            elif evt == "error":
                print("freddy:", e.get("msg"))          # "busy", "not JSON": no id

    async def cmd(self, **c):
        c["id"] = i = next(self._ids)
        fut = asyncio.get_running_loop().create_future()
        self._pending[i] = fut
        await self.ws.send(json.dumps(c))
        r = await asyncio.wait_for(fut, 5)
        if r["evt"] == "error":
            raise FreddyError(f"{c['cmd']}: {r.get('msg')}")
        return r

    async def wait_for(self, pred, timeout=15):
        end = time.monotonic() + timeout
        while not (self.state and pred(self.state)):
            self._state_changed.clear()
            left = end - time.monotonic()
            if left <= 0:
                raise TimeoutError
            try:
                await asyncio.wait_for(self._state_changed.wait(), left)
            except asyncio.TimeoutError:
                raise TimeoutError from None

    # ---- motion helpers ----
    async def shoulder(self, side, to, wait=True):
        await self.cmd(cmd="shoulder", side=side, to=to)
        if wait:
            await asyncio.sleep(0.25)                   # let the phase change show up
            sides = ("L", "R") if side == "both" else (side,)
            await self.wait_for(lambda s: all(s["shoulders"][x]["phase"] == "idle" for x in sides))

    async def elbow(self, side, frac, ms=500, wait=True):
        """frac: 0 = out (home), 1 = fully in."""
        e = self.state["elbows"][side]
        pos = round(e["min"] + frac * (e["max"] - e["min"]))
        await self.cmd(cmd="elbow", side=side, pos=pos, ms=ms)
        if wait:
            await asyncio.sleep(ms / 1000 + 0.05)

    async def look(self, pct, wait=True):
        if not self.state["eyes"]["cal"]:
            return
        await self.cmd(cmd="eyes", to=pct)
        if wait:
            await asyncio.sleep(0.25)
            await self.wait_for(lambda s: s["eyes"]["phase"] == "idle", timeout=15)

    async def lights(self, effect, level=None):
        c = {"cmd": "leds", "effect": effect}
        if level is not None:
            c["level"] = level
        await self.cmd(**c)

    async def stop(self):
        await self.ws.send(json.dumps({"cmd": "stop"}))

    # ---- speech ----
    async def speak(self, pcm_chunks, rate=16000, buffer_ms=300):
        """pcm_chunks: an async iterator of 16-bit mono PCM bytes (e.g. from your TTS)."""
        await self.cmd(cmd="stream", rate=rate, buffer_ms=buffer_ms)
        bps, lead = rate * 2, (buffer_ms + 200) / 1000
        sent, t0 = 0.0, time.monotonic()
        frame = bps * 60 // 1000                        # 60 ms frames
        async for chunk in pcm_chunks:
            for i in range(0, len(chunk), frame):
                d = chunk[i:i + frame]
                ahead = sent - (time.monotonic() - t0)
                if ahead < 0:
                    t0 = time.monotonic() - sent        # fell behind: don't burst
                elif ahead > lead:
                    await asyncio.sleep(ahead - lead)
                await self.ws.send(d)
                sent += len(d) / bps
        await self.cmd(cmd="stream_end")
        await self.wait_for(lambda s: s["audio"]["now"] == "", timeout=sent + 5)

    async def hush(self):
        await self.cmd(cmd="sound", stop=True)
```

Example gestures on top of it:

```python
async def wave(f):                     # left hand
    await f.shoulder("L", "up")
    for frac in (0.9, 0.2, 0.9, 0.2):
        await f.elbow("L", frac, ms=450)
    await f.shoulder("L", "down")

async def talk(f, pcm_chunks):         # lights and small right-elbow moves while speaking
    await f.lights("flicker", 90)
    async def fidget():
        for frac in itertools.cycle((0.6, 0.85, 0.7, 0.95)):
            await f.elbow("R", frac, ms=600)
            await asyncio.sleep(0.8)
    t = asyncio.create_task(fidget())
    try:
        await f.speak(pcm_chunks)
    finally:
        t.cancel()
        await f.lights("steady", 80)
```

## 9. Exposing Freddy to the LLM

Give the agent a small set of **high-level tools** and let your code turn them into commands.

| Tool | Parameters | Maps to |
| --- | --- | --- |
| `gesture` | `name`: wave, point_mic, shrug, both_arms_up, rest | A gesture function |
| `look` | `direction`: left, slight_left, center, slight_right, right (from the visitor's side) | `eyes.to` −100 / −50 / 0 / 50 / 100 |
| `set_mood_lights` | `mood`: calm, excited, spooky, off | breathe / flicker / stock_flicker / off |
| `play_sound` | `clip`: one of the uploaded clip names (list them in the tool description) | `sound` |

Speech isn't a tool: the agent's reply text goes to TTS. Lights during speech are automatic.

Good habits:
- **Don't make speech wait on gestures.** Start the arm moving and the TTS at the same time; a 4-second shoulder raise must not delay the words.
- **Debounce the agent.** If it asks for a wave twice in one turn, or a shoulder gesture while one is running, drop or queue it. The gesture layer is the place to enforce section 6, not the prompt.
- **Gestures fail soft.** If Freddy is offline or has a fault, the conversation keeps going and the tool returns "couldn't move right now" rather than an exception.
- Check which direction "left" is: Freddy's left is the visitor's right. Decide which one the tool means, and document it in the tool description.

## 10. Latency budget

Speech-to-text, then the LLM, then text-to-speech, then Freddy's 300 ms buffer, easily adds up to 1.5–3 s before he starts talking. To make that feel natural:
- Stream every stage into the next: partial STT, the LLM's streamed tokens into TTS sentence by sentence, TTS audio into `speak()` as it's produced.
- Cover the gap with something physical: the lights to `breathe`, a small elbow move, or the eyes turning toward the person, as soon as you detect they've finished talking.
- Prerecorded fillers ("Hmm…", a laugh) as clips start instantly.

## 11. Developing without Freddy

Most of the controller can be built and tested without the hardware.
- **Write a fake Freddy:** a small WebSocket server that acks commands, simulates the phases (a shoulder goes `lifting` for 3.7 s, then `idle`), keeps a believable state object, and accepts and discards (or plays locally) the audio stream. The state shape in section 5 is the contract.
- **Make the host configurable**, so you can switch between the fake and the real Freddy.
- **On the real Freddy,** the web page (`http://<ip>/`) shows the same state live, plus a log. Keep it open while testing: it's the easiest way to see what your controller is actually doing, and it has a big STOP button.

## 12. Known gaps

- The motion sensor input isn't wired, so `inputs.pir` is always false. Detect visitors with the camera or mic.
- Elbow positions are estimates (no sensor). Shoulder positions are estimates corrected at the switches; `pos` is accurate at 0 and 1, rough in between.
- There's no status for elbows "moving", only the time you asked for.
- The firmware has no authentication on the movement API, so keep it on a home network.
