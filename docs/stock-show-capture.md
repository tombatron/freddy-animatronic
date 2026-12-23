# Capturing the stock show

Goal: record exactly what the stock control box does in one show (elbow frames, shoulder moves, eye motor, eye lights, and when the speaker talks), so it can be turned into a show file for the custom firmware and replayed note for note. This is milestone 2b in the [firmware plan](firmware-plan.md).

## Why Freddy's real arms are plugged in

The stock show is closed-loop on the shoulders. It lifts with a gentle drive until the **home switch opens**, then about 1.2 s more, and lowers until the home switch closes again. It never reaches the top switch. With no arm connected, the box reads the home switch as open from the start, so the lift and lower timings come out wrong. With the real arms connected, the box runs its normal show, and the capture also tells us **how high the stock show lifts**. That matters because the custom firmware's "up" means the top switch, so the replay has to stop part way.

The elbows, eyes and lights are one-way outputs: the box drives them the same whatever is attached. They still go through the breakouts, so Freddy moves while we record.

## Setup

1. Unplug Freddy from the custom board. Plug him into the **spare stock control box** through the Phase 1 [cable breakouts](phase1-harness.md#cable-breakouts), with power through the [power breakout](phase1-harness.md#power-breakout). Leave the PIR unplugged so only the trigger starts the show.
2. Wire the taps to an ESP32-S3 running [`freddy_show_capture`](../firmware/freddy_show_capture/). Use one 47k/22k divider per analog input: the Phase 1 tap board has ten, and the head logging board has seven.

| ESP32 | Tap | Notes |
| --- | --- | --- |
| GPIO1 / GPIO2 | Right arm cable 1: black / red | Shoulder motor: direction and drive strength |
| GPIO3 / GPIO4 | Left arm cable 1: black / red | |
| GPIO5 / GPIO6 | Right / left arm cable 3: yellow | Home switch: 0 V at home, about 3.45 V raised |
| GPIO7 | Head cable 3: orange | Eye motor, switched to ground |
| GPIO8 / GPIO9 | Head cable 2: yellow / white | Eye LEDs |
| GPIO10 / GPIO11 | Speaker: one lead each, at the stock box's speaker terminals | The "talking" envelope, for lining up the audio recording |
| GPIO12 | Trigger jack tip | Logs the press |
| GPIO13 | Power breakout + | Supply sag |
| GPIO17 / GPIO18 | Right / left arm cable 2: signal, **each through 1 kΩ, no divider** | Elbow frames. Check each one first: it must measure under 3.6 V. On the **left** arm, the signal is the **black** wire |
| GND | Power breakout − | **Required.** Without a common ground, every reading is wrong |
| GPIO21 (optional) | Optocoupler to the trigger jack | So the ESP32 presses the trigger: GPIO21 → 330 Ω → PC817 anode, cathode → GND, and the transistor side across the jack's tip and sleeve. Without it, press your own trigger |

3. Before connecting the ESP32: with the box powered and idle, check that every divider junction reads under 3.1 V. Then connect the ESP32, open the serial monitor and press `v`: the live voltages should look like the hardware map (motor lines near 0 or the supply, home switches at 0 V with the arms down).

## Recording

1. Start the audio recording on the computer, if you're capturing sound too (see below).
2. Log the serial output to a file: `cat /dev/ttyACM0 | tee capture.txt` (or the Arduino serial monitor, then copy it out).
3. Press `g` (the ESP32 presses the trigger) or `r` (then press your trigger yourself). It records for 45 s, which covers the ~30 s show, then prints `END`.
4. Do it two or three times. If the runs agree, we know the show doesn't vary.

The output is plain text: `A,…` rows every 10 ms with every channel's average (volts × 100) and the speaker's biggest swing, `E,…` lines for every elbow frame (side, position, move time, and whether the checksum matched), and `T,…` when the trigger was pressed.

## Just the sound (the quick version)

[`freddy_sound_capture`](../firmware/freddy_sound_capture/) records the stock box's speaker with the ESP32's ADC: 16 kHz, 40 s, straight to a file over USB. Parts: an ESP32-S3 and two 47k/22k dividers. No computer audio input is involved, so the "bridged amp" risk below doesn't apply.

1. Leave the speaker connected to the box (it's the amp's load). Tap its two leads: lead A → 47k → GPIO1 with 22k from GPIO1 to GND, and lead B → 47k → GPIO2 with 22k from GPIO2 to GND. Then ESP32 GND → the box's ground (the power breakout's −). Don't connect either speaker lead straight to ground.
2. Start logging: `stty -F /dev/ttyACM0 raw -echo && cat /dev/ttyACM0 > show.raw`
3. In a second terminal, `printf r > /dev/ttyACM0` (or press BOOT), then press Freddy's trigger. It records 40 s and stops by itself; then Ctrl-C the `cat`.
4. `python3 tools/sound_capture_to_wav.py show.raw stock-show.wav` removes the DC offset and rumble, trims the silence at both ends and normalizes. Then add `stock-show.wav` on Freddy's Sounds tab.

The converter prints how loud the recording was. A very quiet one usually means a missing ground or a divider on the wrong pin. `late=` at the end counts samples taken late, and it should be 0.

## The sound

The harness only records *when* the speaker is active, not the sound itself. For the audio, record the speaker separately on the computer. Be careful: the stock amp may drive the speaker "bridged", where neither lead is ground. If the computer's ground is tied to the box (through the ESP32's USB, for example), plugging a speaker lead straight into it can short one side of the amp. Keep the speaker connected, tap across it through a divider (about 10 kΩ in series, 1 kΩ across the input), use a line input if there is one, and put a ground-loop isolator in between. The converter lines the recording up with the harness's speaker envelope, so the two don't need to start together.

## Afterwards

Send the capture (and the audio). The converter, `tools/stock_to_show.py`, gets written against a real capture: it will turn the elbow frames into elbow steps, the motor edges into shoulder steps (with the partial-lift height worked out from your arms' calibrated raise times), the eye motor and LEDs into eye and light steps, and line the audio up as a clip that starts on cue.
