# Freddy Animatronic: custom controller

Reverse-engineering the control board of a Spirit Halloween Freddy Fazbear animatronic, so it can be replaced with an ESP32-S3 that runs custom reactions (and later, sound and AI).

**Project site:** [tombatron.github.io/freddy-animatronic](https://tombatron.github.io/freddy-animatronic/), the whole story on one page.

**Status (December 2026):** Phase 1 (listen and decode) is complete. Phase 2 (a custom, drop-in controller board) has hardware: the [rev A PCB](docs/phase2-pcb.md) is built and brought up ([checklist](docs/revA-bringup.md)), and runs the head, both shoulders, both elbows and the speaker from [`freddy_pcb_test`](firmware/freddy_pcb_test/). Rev B, with everything rev A taught folded in (including readable shoulder limit switches), is designed and ready to order for anyone who wants to build one. Next: show firmware on the PCB.

| Part | What it is | Status |
| --- | --- | --- |
| Shoulders | Reversing DC motor (~2 Ω) + home and top limit switches | Decoded and driven from the PCB, both arms |
| Elbows | Smart serial servo module, 9600 baud, custom frames | Decoded and driven from the PCB |
| Eyes | Sweep motor (cam disc), LEDs; the home switch broke and was replaced by an AS5600 angle sensor | Driven from the PCB, positioned by angle |
| Trigger | 3.5mm jack, contact closure | Confirmed |
| PIR motion sensor | 3-wire sensor | Measured: yellow = ~7V power, orange = signal (~1.3V on motion) |

## System overview

```mermaid
flowchart LR
    PSU["7.2V 4A adapter"] --> PB["Power breakout<br/>5A fuse + GND tap"]
    PB --> SB["Stock board SD03-122<br/>(FMD FT60E122 MCU)"]
    SB -- "cable 1: H-bridge" --> SH["Shoulder motors x2"]
    SB -- "cable 3: 3.3V, GND, switch" --> SS["Shoulder switches x2"]
    SB -- "cable 2: 7V, GND, 9600 serial" --> EL["Elbow servo modules x2"]
    SB -- "head 3: switched" --> EM["Eye sweep motor"]
    SB -- "head 1: pull-up" --> EH["Eye home switch"]
    SB -- "head 2: switched" --> LED["Eye LEDs"]
    PIR["PIR sensor"] --> SB
    TRIG["Trigger jack"] --> SB
```

In Phase 2 the stock board is removed and an ESP32-S3 controller plugs into the same connectors.

## Repository layout

| Path | Contents |
| --- | --- |
| [docs/hardware-map.md](docs/hardware-map.md) | Every cable and wire, with its role and measured voltages |
| [docs/arms.md](docs/arms.md) | Shoulder drive, shoulder switch, elbow overview, measured ranges |
| [docs/elbow-protocol.md](docs/elbow-protocol.md) | The elbow serial protocol and checksum, and how it was cracked |
| [docs/head.md](docs/head.md) | Eye motor, home switch and LEDs |
| [docs/phase1-harness.md](docs/phase1-harness.md) | How the listening harness, tap boards and test rigs are built |
| [docs/tooling.md](docs/tooling.md) | Arduino IDE, picocom, PulseView/sigrok setup (Arch Linux and Windows) |
| [docs/troubleshooting.md](docs/troubleshooting.md) | Lessons learned the hard way |
| [docs/phase2-plan.md](docs/phase2-plan.md) | Requirements and parts for the custom controller |
| [docs/head-bench-test.md](docs/head-bench-test.md) | Head bench test: what else can the eyes do (speed, reverse, aim, glances, LED effects)? |
| [docs/phase2-power-test.md](docs/phase2-power-test.md) | Breadboard power test: does the 5V rail survive a shoulder lift? |
| [docs/firmware-plan.md](docs/firmware-plan.md) | Plan for the final firmware: drivers, safety, show engine and format, voice, API, web pages, milestones |
| [docs/phase2-pcb.md](docs/phase2-pcb.md) | Controller PCB (rev A built, rev B ready): KiCad project, GPIO map, connectors, bring-up results, ordering, enclosure |
| [docs/revA-bringup.md](docs/revA-bringup.md) · [docs/revA-board-pretest.md](docs/revA-board-pretest.md) | Bring-up checklist, and a trace-by-trace test of a bare board before soldering |
| [docs/future-improvements.md](docs/future-improvements.md) | Later upgrades: eye angle sensor (AS5600 on the eye pivot), stock-compatible eye switch replacement, servo-driven eyes + radar tracking |
| [hardware/controller/](hardware/controller/) | KiCad project, fab files for JLCPCB, renders, enclosure, BOM, net list |
| [schematics/](schematics/) | Phase 1 SVG schematics (`tools/make_schematics.py`) and the controller schematic exported from KiCad |
| [firmware/](firmware/) | ESP32-S3 Arduino sketches (loggers, sniffer, elbow controllers) |
| [tools/](tools/) | `deploy-freddy.sh` (pull, build and install the firmware over WiFi), `freddy-sound.py` (stream, upload and play sound), `freddy-spotify.sh` (Freddy as a Spotify Connect speaker), `voice/make_espeak_bundle.py` (the English eSpeak-NG bundle built into the firmware), `elbow_frame.py` (build and check frames), schematic generators, `kicad/` (generates the controller's KiCad project and enclosure from `design.py`) |
| [captures/](captures/) | Raw logs from the stock board, used for the analysis |

## Quick start: move an elbow

1. Build the elbow replay rig ([docs/phase1-harness.md](docs/phase1-harness.md#elbow-replay-rig)), with the stock board disconnected.
2. Flash [`firmware/freddy_elbow_controller`](firmware/freddy_elbow_controller/) to an ESP32-S3.
3. `picocom -b 115200 /dev/ttyACM0`, press `h` to home, then use the arrow keys to jog.

Or build any frame by hand:

```bash
python3 tools/elbow_frame.py build -400 1500
# AB 01 09 41 70 FE DC 05 45
```

## Safety notes

- Every ESP32 input goes through a 47k/22k divider (7.6V becomes 2.4V) or a 1kΩ series resistor. Nothing on the harness is wired straight to a GPIO.
- **Always tie the ESP32's ground to Freddy's ground.** A missing ground caused most of the confusing readings during Phase 1.
- Elbow commands are clamped to the measured ranges (settings, defaulting to right −700..290 and left −690..−120).
