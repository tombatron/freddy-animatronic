# Freddy Animatronic: custom controller

A Spirit Halloween Freddy Fazbear animatronic does one fixed 30-second show. This project reverse-engineered every cable, replaced the stock control box with a custom ESP32-S3 board, and gave Freddy new firmware. He can now be driven live from a web page, play shows built on a timeline, play any sound, and say whatever you type in a creepy voice.

It started as a summer reading challenge prize and a dad who said customizing it would be easy. **The story, and the project in one page:** [tombatron.github.io/freddy-animatronic](https://tombatron.github.io/freddy-animatronic/).

Built with a lot of help from Claude. Not affiliated with Spirit Halloween or the makers of Five Nights at Freddy's.

## Status (December 2026)

- **Phase 1, listen and decode:** complete. Every cable is mapped, and the elbow servos' serial protocol and checksum are cracked.
- **Phase 2, a drop-in controller board:** [rev A](docs/phase2-pcb.md) is built (by PCBWay), brought up ([checklist](docs/revA-bringup.md)) and running Freddy. Rev B folds in everything rev A taught: readable shoulder switches, pull-ups that keep the shoulders braked while booting, fixed and fully labeled footprints ([what changed](docs/phase2-pcb.md#what-changed-in-rev-b)). It's designed, routed and DRC clean, ready to order, but not built.
- **Firmware:** [`firmware/freddy`](firmware/freddy/), version 1.10.0. From the [firmware plan](docs/firmware-plan.md):

| Milestone | What | Status |
| --- | --- | --- |
| 1 | Core and live control: drivers, safety, API, web page, over-the-air updates | Done |
| 2a | Show engine: JSON shows, play from the page or the API, start part way in | Done |
| 2b | Recreate the stock show by capturing the spare control box | Capture rig and sketch ready ([how](docs/stock-show-capture.md)); converter after the first capture |
| 2c | Triggers and modes: PIR, trigger jack, armed/manual/asleep | Waiting on the PIR being wired up |
| 3 | Sound: clips, live streaming, sound steps in shows | Done |
| 4 | Voice: type-to-speak (Piper neural voices, eSpeak fallback) with creepy/demon/robot effects | Done. The live voice changer is built, but needs HTTPS (a home server), so it stays hidden |
| 5 | Show builder: a timeline on the page | Done |

**Known issues:** the Piper voices are too heavy for an iPad (a laptop works; the iPad does everything else). On rev A, the right shoulder strains during boot and USB flashing until a pull-up is added (rev B has them; see [phase2-pcb.md](docs/phase2-pcb.md#what-changed-in-rev-b)); updating over WiFi avoids most of it.

| Part | What it is | Status |
| --- | --- | --- |
| Shoulders | Reversing DC motor (~2 Ω), with home and top limit switches | Driven with current sensing; the switches are read through a small bodge on rev A |
| Elbows | Smart serial servo modules, 9600 baud, custom 9-byte frames | Driven directly, within adjustable limits |
| Eyes | Sweep motor on a cam disc, plus LEDs. The home switch broke and was replaced by an AS5600 angle sensor | Calibrated by one sweep, five positions, sweep mode, LED effects |
| Speaker | MAX98357A I2S amp on the board | Clips, live streams and voices |
| Trigger | 3.5 mm jack, contact closure | On the board and read; not used for anything yet (milestone 2c) |
| PIR motion sensor | 3-wire sensor: yellow = ~7 V power, orange = signal (~1.3 V on motion) | Not connected yet |

## How it fits together

```mermaid
flowchart LR
    PSU["7.2V 4A adapter"] --> CB["Controller board<br/>ESP32-S3"]
    CB -- "2x DRV8874 + current sense" --> SH["Shoulder motors"]
    SW["Shoulder switches"] --> CB
    CB -- "2x UART, 9600 baud" --> EL["Elbow servos"]
    CB -- "TB6612" --> EYE["Eye motor + LEDs"]
    AS["AS5600 eye angle<br/>(Qwiic)"] --> CB
    CB -- "MAX98357A" --> SPK["Speaker"]
    PIR["PIR / trigger jack"] --> CB
    CB <-- "WiFi: web page + JSON WebSocket API" --> UI["Laptop / iPad browser<br/>PC scripts"]
```

The board plugs into Freddy's own connectors through short pigtails, so nothing on Freddy is cut. The stock wiring, before any of this, is in the [hardware map](docs/hardware-map.md).

## Running Freddy

1. **Build the board.** Order it from the fab files, test the bare board, and assemble it one step at a time. See [phase2-pcb.md](docs/phase2-pcb.md), the [pre-solder test](docs/revA-board-pretest.md) and the [bring-up checklist](docs/revA-bringup.md). [`freddy_pcb_test`](firmware/freddy_pcb_test/) checks every subsystem from a web page.
2. **Flash the firmware.** Copy `firmware/freddy/secrets.h.example` to `secrets.h` and fill in your WiFi. Without it, Freddy starts his own access point instead. Libraries: ESP Async WebServer and Async TCP (ESP32Async), and ArduinoJson 7. Board settings: ESP32S3 Dev Module, USB CDC On Boot **Enabled**, Flash 16MB, PSRAM OPI, Partition Scheme **Custom**. With arduino-cli:
   ```bash
   arduino-cli compile --fqbn esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi,PartitionScheme=custom firmware/freddy
   ```
3. **Calibrate.** Open `http://freddy.local` (it redirects to the IP). In Settings (PIN 1987 until you change it), calibrate the eyes and each arm, and adjust the elbow limits if needed.
4. **Update over WiFi from then on:** `tools/deploy-freddy.sh` pulls, builds and installs. Or upload `freddy.ino.bin` from Settings.

The page has five tabs. **Control** has the arms, eyes, lights, sound, Say something and the show picker. **Shows** has the show builder, **Sounds** your clips, **Status** the readings and log, and **Settings** the calibration and tuning. A PC can do everything the page does through the WebSocket API at `/api`: see the **[API reference](docs/api.md)**. `tools/freddy-sound.py` streams and uploads sound from the command line.

## Repository layout

| Path | Contents |
| --- | --- |
| [docs/hardware-map.md](docs/hardware-map.md) | Every cable and wire, with its role and measured voltages |
| [docs/arms.md](docs/arms.md) | Shoulder drive, shoulder switches, elbow overview, measured ranges |
| [docs/elbow-protocol.md](docs/elbow-protocol.md) | The elbow serial protocol and checksum, and how it was cracked |
| [docs/head.md](docs/head.md) | Eye motor, home switch and LEDs |
| [docs/phase1-harness.md](docs/phase1-harness.md) | How the listening harness, tap boards and test rigs are built |
| [docs/tooling.md](docs/tooling.md) | Arduino IDE, picocom, PulseView/sigrok setup (Arch Linux and Windows) |
| [docs/troubleshooting.md](docs/troubleshooting.md) | Lessons learned the hard way |
| [docs/phase2-plan.md](docs/phase2-plan.md) | Requirements and parts for the custom controller |
| [docs/head-bench-test.md](docs/head-bench-test.md) | Head bench test: what else can the eyes do? |
| [docs/phase2-power-test.md](docs/phase2-power-test.md) | Breadboard power test: does the 5V rail survive a shoulder lift? |
| [docs/phase2-pcb.md](docs/phase2-pcb.md) | The controller PCB (rev A built, rev B ready): KiCad project, GPIO map, connectors, bring-up results and bodges, ordering, enclosure |
| [docs/revA-bringup.md](docs/revA-bringup.md) · [docs/revA-board-pretest.md](docs/revA-board-pretest.md) | Bring-up checklist, and a trace-by-trace test of a bare board before soldering |
| [docs/firmware-plan.md](docs/firmware-plan.md) | The firmware: design, safety, show format, sound, voice, API, web page, milestones, and what was learned on the bench |
| [docs/ai-controller-guide.md](docs/ai-controller-guide.md) | Handoff guide for building an AI conversation controller: architecture, the protocol, pacing rules, streaming TTS, a tested Python client, LLM tool design |
| [docs/api.md](docs/api.md) | The API reference: WebSocket commands and state, live audio streaming, HTTP endpoints, and notes for building a conversational controller |
| [docs/stock-show-capture.md](docs/stock-show-capture.md) | Recording the stock show from the spare control box, to replay it on the custom board |
| [docs/future-improvements.md](docs/future-improvements.md) | Later upgrades: servo-driven eyes, radar tracking, eye sensor mounting notes |
| [docs/index.html](docs/index.html) | The project site (GitHub Pages) |
| [hardware/controller/](hardware/controller/) | KiCad project, fab files (in JLCPCB's format; rev A was made by PCBWay), renders, enclosure, BOM, net list |
| [schematics/](schematics/) | Phase 1 SVG schematics (`tools/make_schematics.py`) and the controller schematic exported from KiCad |
| [firmware/](firmware/) | `freddy` (the firmware Freddy runs), `freddy_pcb_test` (board bring-up), and the Phase 1 and bench sketches (loggers, sniffer, elbow and head tests) |
| [tools/](tools/) | `deploy-freddy.sh` (pull, build and install over WiFi), `freddy-sound.py` (stream, upload and play sound), `sound_capture_to_wav.py` (the stock show's sound, recorded with `freddy_sound_capture`), `freddy-spotify.sh` (Spotify Connect; blocked by Spotify for newer accounts), `voice/make_espeak_bundle.py` (the eSpeak-NG bundle built into the firmware), `elbow_frame.py` (build and check elbow frames), schematic generators, `kicad/` (generates the controller's KiCad project and enclosure from `design.py`) |
| [captures/](captures/) | Raw logs from the stock board, used for the analysis |

## Bench tools: move an elbow without the board

From Phase 1, with the stock board disconnected:

1. Build the elbow replay rig ([docs/phase1-harness.md](docs/phase1-harness.md#elbow-replay-rig)).
2. Flash [`firmware/freddy_elbow_controller`](firmware/freddy_elbow_controller/) to an ESP32-S3.
3. Run `picocom -b 115200 /dev/ttyACM0`, press `h` to home, then jog with the arrow keys.

Or build any frame by hand:

```bash
python3 tools/elbow_frame.py build -400 1500
# AB 01 09 41 70 FE DC 05 45
```

## Safety notes

- Nothing on Freddy's harness is wired straight to a GPIO. Inputs go through a divider (7.6 V becomes 2.4 V) or a 1 kΩ series resistor.
- **Always tie the ESP32's ground to Freddy's ground.** A missing ground caused most of the confusing readings in Phase 1.
- **Check the colors before plugging in anything that fits more than one way,** above all the head's 2-wire cables. Swapping two of those is what made the stock box smoke.
- The firmware clamps the elbows to their limits (right −700…290 and left −690…−120 by default, adjustable in Settings). It stops a shoulder on its switches, on contact, or at a 2.5 A trip, stops everything if the motor rail sags, and has a STOP button that always wins.
- On rev A, unplug the motor supply for USB uploads until the right shoulder's boot pull-up is fitted.
