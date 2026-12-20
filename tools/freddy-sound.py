#!/usr/bin/env python3
"""Sound for Freddy from the command line. Python 3 standard library only.

  freddy-sound.py stream laugh.mp3           play a file live through Freddy (not saved)
  freddy-sound.py upload laugh.mp3 [-n NAME] save it as a clip (for shows and the Sound card)
  freddy-sound.py play laugh                 play a saved clip
  freddy-sound.py stop                       stop the sound
  freddy-sound.py volume 70                  set the volume (0-100)
  freddy-sound.py list                       list the saved clips

  # live from a microphone (Linux): raw 16 kHz mono 16-bit on stdin
  arecord -q -f S16_LE -r 16000 -c 1 -t raw | freddy-sound.py stream -

  # music: higher rate and a bigger buffer (stdin must then be 24 kHz mono 16-bit)
  freddy-sound.py --music stream song.mp3

Streaming from stdin keeps going through pauses in the input (it restarts the stream when the
input resumes). If someone presses STOP or plays a clip on Freddy, the stream stays quiet until
the input next pauses (e.g. pause or skip in Spotify).

Any format works if ffmpeg is installed; without it, only WAV files (16-bit PCM).
The host is freddy.local, or -H / $FREDDY_HOST.
"""
import argparse, array, base64, io, json, os, shutil, socket, struct, subprocess, sys, threading, time
import urllib.parse, urllib.request, wave

RATE = 16000                                     # clips are always 16 kHz


# ---------------------------------------------------------------- audio in

def load_pcm(path, rate=RATE):
    """Any audio file -> mono 16-bit little-endian PCM bytes at the given rate."""
    if shutil.which("ffmpeg"):
        r = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-f", "s16le", "-ac", "1", "-ar", str(rate), "-"],
                           stdout=subprocess.PIPE)
        if r.returncode == 0:
            return r.stdout
        sys.exit(f"ffmpeg couldn't read {path}")
    try:
        w = wave.open(path, "rb")
    except (wave.Error, EOFError):
        sys.exit(f"{path}: not a WAV file, and ffmpeg isn't installed to convert it")
    if w.getsampwidth() != 2:
        sys.exit(f"{path}: needs 16-bit PCM (or install ffmpeg)")
    ch, src_rate = w.getnchannels(), w.getframerate()
    s = array.array("h", w.readframes(w.getnframes()))
    if sys.byteorder == "big":
        s.byteswap()
    if ch > 1:                                   # downmix
        s = array.array("h", (sum(s[i:i + ch]) // ch for i in range(0, len(s), ch)))
    if src_rate != rate:                        # linear resample
        n = int(len(s) * rate / src_rate)
        out = array.array("h", bytes(2 * n))
        for i in range(n):
            x = i * src_rate / rate
            j = int(x)
            f = x - j
            a = s[j]
            b = s[j + 1] if j + 1 < len(s) else a
            out[i] = int(a + (b - a) * f)
        s = out
    if sys.byteorder == "big":
        s.byteswap()
    return s.tobytes()


def wav_bytes(pcm):
    buf = io.BytesIO()
    with wave.open(buf, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(pcm)
    return buf.getvalue()


# ---------------------------------------------------------------- a minimal WebSocket client

class WS:
    def __init__(self, host, path="/api"):
        port = 80
        if ":" in host:
            host, port = host.rsplit(":", 1)
            port = int(port)
        self.s = socket.create_connection((host, port), timeout=10)
        key = base64.b64encode(os.urandom(16)).decode()
        self.s.sendall((f"GET {path} HTTP/1.1\r\nHost: {host}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                        f"Sec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\n\r\n").encode())
        head = b""
        while b"\r\n\r\n" not in head:
            c = self.s.recv(1)
            if not c:
                sys.exit("connection closed during the handshake")
            head += c
        if b" 101 " not in head.split(b"\r\n")[0]:
            sys.exit("Freddy didn't accept the WebSocket: " + head.split(b"\r\n")[0].decode())
        self.lock = threading.Lock()
        self.next_id = 1

    def send(self, payload, opcode):
        mask = os.urandom(4)
        n = len(payload)
        hdr = bytes([0x80 | opcode])
        if n < 126:
            hdr += bytes([0x80 | n])
        elif n < 65536:
            hdr += bytes([0x80 | 126]) + struct.pack(">H", n)
        else:
            hdr += bytes([0x80 | 127]) + struct.pack(">Q", n)
        body = bytes(b ^ mask[i & 3] for i, b in enumerate(payload))
        with self.lock:
            self.s.sendall(hdr + mask + body)

    def _exact(self, n):
        d = b""
        while len(d) < n:
            c = self.s.recv(n - len(d))
            if not c:
                raise ConnectionError("closed")
            d += c
        return d

    def recv(self):
        b0, b1 = self._exact(2)
        n = b1 & 0x7F
        if n == 126:
            n = struct.unpack(">H", self._exact(2))[0]
        elif n == 127:
            n = struct.unpack(">Q", self._exact(8))[0]
        return b0 & 0x0F, self._exact(n)

    def close(self):
        try:
            self.send(b"", 8)
            self.s.close()
        except OSError:
            pass

    def command(self, obj):
        """Send a command; return its ack or error (skipping the state and log pushes)."""
        obj["id"] = self.next_id
        self.next_id += 1
        self.send(json.dumps(obj).encode(), 1)
        while True:
            op, data = self.recv()
            if op != 1:
                continue
            m = json.loads(data)
            if m.get("id") == obj["id"]:
                return m


# ---------------------------------------------------------------- commands

def check(reply):
    if reply.get("evt") == "error":
        sys.exit("Freddy says: " + reply.get("msg", "error"))
    return reply


def stream(host, src, rate, buffer_ms):
    ws = WS(host)
    start = {"cmd": "stream", "rate": rate, "buffer_ms": buffer_ms}
    check(ws.command(dict(start)))
    st = {"started": time.monotonic(), "last_send": 0.0, "muted": False}

    # From here on just drain what Freddy pushes (so his side never backs up), and notice when
    # he stops playing our stream (STOP, or a clip) while we're still sending.
    def drain():
        try:
            while True:
                op, data = ws.recv()
                if op != 1:
                    continue
                m = json.loads(data)
                if m.get("evt") == "error":
                    print("Freddy says:", m.get("msg"), file=sys.stderr)
                elif m.get("evt") == "state":
                    now = time.monotonic()
                    playing = (m.get("audio") or {}).get("now") == "stream"
                    if not playing and not st["muted"] and now - st["started"] > 1.5 and now - st["last_send"] < 0.3:
                        st["muted"] = True
                        print("Freddy stopped the stream; quiet until the input pauses", file=sys.stderr)
        except Exception:
            pass
    threading.Thread(target=drain, daemon=True).start()

    bps = rate * 2
    chunk = bps * 60 // 1000                     # 60 ms per frame
    lead = (buffer_ms + 200) / 1000              # stay this far ahead of real time, no further
    sent, t0, last_in = 0.0, time.monotonic(), time.monotonic()

    def send(d):
        nonlocal sent, t0
        now = time.monotonic()
        ahead = sent - (now - t0)
        if ahead < 0:
            t0 = now - sent                      # fell behind (a pause): don't burst to catch up
        elif ahead > lead:
            time.sleep(ahead - lead)
        ws.send(d, 2)
        sent += len(d) / bps
        st["last_send"] = time.monotonic()

    try:
        if src == "-":
            while True:
                d = sys.stdin.buffer.read(chunk)
                if not d:
                    break
                now = time.monotonic()
                if now - last_in > 0.5:          # the input paused and came back: start again
                    st["muted"] = False
                    ws.send(json.dumps(start).encode(), 1)
                    st["started"] = now
                    sent, t0 = 0.0, now
                    time.sleep(0.1)
                last_in = now
                if not st["muted"]:
                    send(d)
        else:
            pcm = load_pcm(src, rate)
            print(f"streaming {len(pcm) / bps:.1f} s")
            for i in range(0, len(pcm), chunk):
                if st["muted"]:
                    break
                send(pcm[i:i + chunk])
    except KeyboardInterrupt:
        ws.send(json.dumps({"cmd": "sound", "stop": True}).encode(), 1)
        ws.close()
        return
    ws.send(json.dumps({"cmd": "stream_end"}).encode(), 1)
    time.sleep(0.5)
    ws.close()


def upload(host, path, name):
    if not name:
        base = os.path.splitext(os.path.basename(path))[0].lower()
        name = "".join(c if c.isalnum() or c in "_-" else "-" for c in base).strip("-")[:24]
    body = wav_bytes(load_pcm(path))
    req = urllib.request.Request(f"http://{host}/clip?name={urllib.parse.quote(name)}", data=body,
                                 headers={"Content-Type": "audio/wav"}, method="POST")
    try:
        urllib.request.urlopen(req, timeout=120)
    except urllib.error.HTTPError as e:
        sys.exit("not saved: " + e.read().decode())
    print(f'saved "{name}" ({(len(body) - 44) / RATE / 2:.1f} s)')


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("-H", "--host", default=os.environ.get("FREDDY_HOST", "freddy.local"))
    p.add_argument("-n", "--name", help="clip name for upload (default: from the file name)")
    p.add_argument("--music", action="store_true", help="stream at 24 kHz with a 1.5 s buffer")
    p.add_argument("--rate", type=int, help="stream sample rate (default 16000, or 24000 with --music)")
    p.add_argument("--buffer", type=int, help="stream buffer in ms (default 300, or 1500 with --music)")
    p.add_argument("action", choices=["stream", "upload", "play", "stop", "volume", "list"])
    p.add_argument("arg", nargs="?")
    a = p.parse_args()
    need = {"stream": "a file (or - for stdin)", "upload": "a file", "play": "a clip name", "volume": "0-100"}
    if a.action in need and a.arg is None:
        p.error(f"{a.action} needs {need[a.action]}")

    if a.action == "stream":
        rate = a.rate or (24000 if a.music else RATE)
        buf = a.buffer or (1500 if a.music else 300)
        stream(a.host, a.arg, rate, buf)
    elif a.action == "upload":
        upload(a.host, a.arg, a.name)
    elif a.action == "list":
        d = json.load(urllib.request.urlopen(f"http://{a.host}/clips", timeout=10))
        for c in d["clips"]:
            print(f'{c["name"]:24} {c["seconds"]:6.1f} s')
        print(f'{d["free"] / 1048576:.1f} MB free')
    else:
        ws = WS(a.host)
        if a.action == "play":
            check(ws.command({"cmd": "sound", "clip": a.arg}))
        elif a.action == "stop":
            check(ws.command({"cmd": "sound", "stop": True}))
        elif a.action == "volume":
            check(ws.command({"cmd": "volume", "level": float(a.arg)}))
        ws.close()


if __name__ == "__main__":
    main()
