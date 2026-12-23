#!/usr/bin/env python3
"""Turn a freddy_sound_capture recording into a WAV for Freddy's Sounds tab.

  python3 tools/sound_capture_to_wav.py show.raw stock-show.wav [--keep-silence]

Removes the DC offset and low rumble, trims the silence before the first sound and after the
last (unless --keep-silence), and normalizes. Standard library only.
"""
import argparse, array, math, sys, wave


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("raw")
    ap.add_argument("wav")
    ap.add_argument("--keep-silence", action="store_true")
    a = ap.parse_args()

    data = open(a.raw, "rb").read()
    i = data.find(b"#FREDDYSND ")
    if i < 0:
        sys.exit("no recording header in the file (was the serial port in raw mode? stty -F /dev/ttyACM0 raw -echo)")
    j = data.index(b"\n", i)
    rate, total = map(int, data[i + 11:j].split())
    body = data[j + 1:j + 1 + total * 2]
    end = data[j + 1 + total * 2:].split(b"\n")[0]
    s = array.array("h", body[:len(body) // 2 * 2])
    if sys.byteorder == "big":
        s.byteswap()
    print(f"{len(s) / rate:.1f} s at {rate} Hz ({len(s)} of {total} samples); {end.decode(errors='replace').strip()}")
    if len(s) < total:
        print("warning: the recording is short; some data didn't arrive")

    # DC and rumble: a gentle one-pole high-pass at about 60 Hz
    k = math.exp(-2 * math.pi * 60 / rate)
    x = [float(v) for v in s]
    y, px, py = [], x[0] if x else 0.0, 0.0
    for v in x:
        py = k * (py + v - px)
        px = v
        y.append(py)

    if not a.keep_silence and y:
        win = rate // 50                          # 20 ms
        rms = [math.sqrt(sum(v * v for v in y[n:n + win]) / win) for n in range(0, len(y) - win, win)]
        floor = sorted(rms)[len(rms) // 10] if rms else 0      # the quietest 10% = the noise floor
        loud = [n for n, r in enumerate(rms) if r > max(floor * 4, 30)]
        if loud:
            a0, a1 = max(0, loud[0] * win - rate // 10), min(len(y), (loud[-1] + 1) * win + rate // 4)
            print(f"sound from {a0 / rate:.2f} s to {a1 / rate:.2f} s")
            y = y[a0:a1]
        else:
            print("warning: no sound found; keeping it all (check the wiring)")

    peak = max((abs(v) for v in y), default=0)
    g = 0.95 * 32767 / peak if peak > 0 else 1
    out = array.array("h", (max(-32768, min(32767, int(v * g))) for v in y))
    if sys.byteorder == "big":
        out.byteswap()
    with wave.open(a.wav, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(out.tobytes())
    print(f"wrote {a.wav}: {len(out) / rate:.1f} s, peak was {peak:.0f} counts" + ("  (very quiet: check the dividers and ground)" if peak < 200 else ""))


if __name__ == "__main__":
    main()
