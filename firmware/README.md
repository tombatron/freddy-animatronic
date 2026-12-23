# Firmware (ESP32-S3, Arduino)

Each sketch lives in its own folder, as the Arduino IDE requires. Board: **ESP32S3 Dev Module**; USB CDC On Boot: Enabled.

| Sketch | Purpose | Talks to Freddy? |
| --- | --- | --- |
| [freddy_logger](freddy_logger/) | Logs tap board rows 1–9 as real voltages (CSV, 200 Hz), with an event-marker button on GPIO10 | Listen only |
| [freddy_head_monitor](freddy_head_monitor/) | Logs the six head wires plus the supply, pair differences and PWM ripple (CSV, 100 Hz) | Listen only |
| [freddy_show_capture](freddy_show_capture/) | Records one stock show from the spare stock box: shoulder motors, home switches, eye motor, LEDs, speaker envelope, trigger and supply (100 Hz), plus every elbow frame from both arms. Can press the trigger itself through an optocoupler. See [stock-show-capture.md](../docs/stock-show-capture.md) | Listen only (optional trigger output) |
| [freddy_sniffer](freddy_sniffer/) | Reads an elbow's serial line on GPIO17 and decodes every frame | Listen only |
| [freddy_elbow_controller](freddy_elbow_controller/) | Drives an elbow: arrow-key jog, home/in/middle, go-to, range check, motion-sense calibration, checksum hunts | **Transmits**: stock board must be disconnected |
| [freddy_head_test](freddy_head_test/) | Original serial head bench test (needs the eye home switch, now broken; superseded by freddy_head_web) on a TB6612: eye motor speed, reverse, aim by timing, glances; LED dimming, breathing, flicker. See [head-bench-test.md](../docs/head-bench-test.md) | **Drives the head**: stock board must be disconnected |
| [freddy_head_web](freddy_head_web/) | The head test with a web dashboard. Positions the eyes from an AS5600 angle sensor on the eye pivot: automatic calibration (one sweep finds full left, center, full right), five positions (full/mid left, center, mid/full right) driven forward-only with learned braking, live head diagram, glance, tour; LED modes; sensor alignment panel. Same libraries and `secrets.h` as freddy_web. See [head-bench-test.md](../docs/head-bench-test.md) | **Drives the head**: stock board must be disconnected |
| [freddy](freddy/) | **The firmware Freddy runs** (see [the plan](../docs/firmware-plan.md)): live control of every part from a web page (laptop, iPad, phone) or the JSON API over a WebSocket at `/api`; shoulders stopped by their limit switches, contact detection and a current trip, with arm calibration; eye calibration, five positions and sweep; LED effects; shows (JSON timelines) with a show builder; sound clips, live streaming and type-to-speak voices; faults, log, STOP, watchdog, motor-rail watch; PIN-protected settings; over-the-air updates (`tools/deploy-freddy.sh`). Needs ESP Async WebServer + Async TCP (ESP32Async) and ArduinoJson 7, and a `secrets.h`. Tools menu: Flash 16MB, PSRAM OPI, **Partition Scheme: Custom**, USB CDC On Boot: Enabled | **Drives everything**: stock board disconnected |
| [freddy_pcb_test](freddy_pcb_test/) | Controller PCB bring-up from a web page (no extra libraries): live VMOT, shoulder currents, switches, trigger, PIR, AS5600 angle; I2C scan; eye LEDs and motor pulse; shoulder pulses (capped, current trip); elbow home/step; amp test tone. Uses `freddy_pcb_pins.h`. See [revA-bringup.md](../docs/revA-bringup.md) | **Drives everything on the PCB**, one button at a time: stock board must be disconnected |
| [freddy_web](freddy_web/) | The power test with a web dashboard over WiFi (Hotwired Turbo, live data over a WebSocket). Start of the final firmware. Needs the "ESP Async WebServer" and "Async TCP" libraries (ESP32Async) and a `secrets.h` (copy `secrets.h.example`) | **Drives a shoulder**: stock board must be disconnected |
| [freddy_power_test](freddy_power_test/) | Phase 2 breadboard power test: shoulder lift cycles while logging VMOT, the 5V rail and motor current; counts resets. See [phase2-power-test.md](../docs/phase2-power-test.md) | **Drives a shoulder**: stock board must be disconnected |
| [freddy_left_test](freddy_left_test/) | Elbow test suite: find device ID, automatic range explorer | **Transmits**: stock board must be disconnected |

**Controller PCB pins:** [`freddy_pcb_pins.h`](freddy_pcb_pins.h) is the controller board's GPIO map, generated from the KiCad design. The bench sketches above still use breadboard pins; sketches for the PCB should copy this header into their folder.

Wiring for each sketch is described in the comment block at the top of its `.ino` file and in [docs/phase1-harness.md](../docs/phase1-harness.md).

The controller sketches clamp positions to the measured elbow ranges. Press `h` (home) after a reset, since the sketch assumes the elbow is at home when it boots.
