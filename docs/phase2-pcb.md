# Phase 2: controller PCB (rev A built, rev B ready)

A carrier board that replaces the stock SD03-122. The ESP32-S3 and the power and driver parts are off-the-shelf modules on headers, so rev A is easy to hand-solder, debug and rework. A later revision can put the parts directly on the board once the design has proven itself.

**Status:** **Rev A was built** by PCBWay with assembly (Nov 2026), from the JLCPCB-format files below. Its fab files are frozen in [`hardware/controller/revA/`](../hardware/controller/revA/) and its full design is commit `fc6a893` (`git tag controller-revA fc6a893` to mark it locally). Rev A was brought up in Dec 2026 and runs Freddy's [firmware](firmware-plan.md), with the faults and bodges listed in [rev A bring-up results](#rev-a-bring-up-results-board-1-dec-2026). **Rev B** is in the main files and folds in everything rev A taught (see [what changed in rev B](#what-changed-in-rev-b)). Rev B hasn't been built; it's here for anyone who wants to.

The KiCad project has the schematic, a 100×100 mm two-layer layout (fully routed, DRC clean), fab files for JLCPCB and a 3D-printable enclosure. Everything is generated from one file, [`tools/kicad/design.py`](../tools/kicad/design.py) (parts, nets, placement), so a change there flows into the schematic, the board and the enclosure. See [KiCad project](#kicad-project) below for how to open, regenerate and order it.

![PCB, 3D](../hardware/controller/renders/pcb_3d.png)

| What | File |
| --- | --- |
| KiCad project (open this) | [hardware/controller/kicad/freddy-controller.kicad_pro](../hardware/controller/kicad/) |
| Schematic | [controller_schematic.pdf](../schematics/controller_schematic.pdf) · [svg](../schematics/controller_schematic.svg) |
| 3D renders | [top](../hardware/controller/renders/pcb_top.png) · [bottom](../hardware/controller/renders/pcb_bottom.png) · [3D](../hardware/controller/renders/pcb_3d.png) · [STEP](../hardware/controller/renders/freddy-controller.step) |
| JLCPCB files | [rev B gerbers zip](../hardware/controller/fab/freddy-controller-revB-gerbers.zip) · [BOM](../hardware/controller/fab/jlc_bom.csv) · [CPL](../hardware/controller/fab/jlc_cpl.csv) |
| Rev A as ordered | [gerbers zip](../hardware/controller/revA/freddy-controller-revA-gerbers.zip) · [BOM](../hardware/controller/revA/jlc_bom.csv) · [CPL](../hardware/controller/revA/jlc_cpl.csv) · [full BOM](../hardware/controller/revA/bom.csv) · [top view](../hardware/controller/revA/pcb_top.png) |
| Full BOM | [bom.csv](../hardware/controller/bom.csv) |
| Net list | [netlist.csv](../hardware/controller/netlist.csv) |
| Enclosure | [freddy_enclosure.scad](../hardware/controller/enclosure/freddy_enclosure.scad) · [base STL](../hardware/controller/enclosure/freddy_enclosure_base.stl) · [lid STL](../hardware/controller/enclosure/freddy_enclosure_lid.stl) |

### Modules (all measured or from the maker's drawing)

- **ESP32-S3-N16R8 dev board** (dual USB-C, YD-ESP32-S3 style, DevKitC-1 pinout): 2×22 pins, rows 1.0" (25.4 mm) apart, 63.6 × 28.1 mm including the antenna overhang. RGB LED on GPIO48.
- **Pololu DRV8874 carrier (#4035)** ×2: 0.6 × 0.7", 2×7 pins, rows 0.5" (Pololu dimension drawing). Seen from the parts side: VIN, GND, OUT1, OUT2, IMODE, FLT, CS in one column; VM, GND, IN1, IN2, PMODE, SLP, VREF in the other. Its pin labels are printed on the **bottom**, so it mounts **chip-up** (headers soldered so the pins come out of the labeled side, the usual way). Power goes into **VIN** (reverse-protected onboard); VM stays unconnected. Onboard 2.49k on CS → 450µA/A × 2.49k = **1.12 V/A**; VREF is pulled up to SLP through 10k, so with SLP at 3.3V the limit is **≈2.9A** with no mods. The VIN/OUT column faces each arm's connectors. (The bench DRV8876 is a different red board; see the [power test](phase2-power-test.md).)
- **TB6612 breakout** (red clone, pin labels printed on the **bottom**): 2×8, rows 0.6". Logic column PWMA, AIN2, AIN1, STBY, BIN1, BIN2, PWMB, GND; power column VM, VCC, GND, AO1, AO2, BO2, BO1, GND. Rev B mounts it chip-up like the Pololus. Rev A's footprint is mirrored from that (see below).
- **MAX98357A breakout** (Adafruit-style): 1×7 (LRC, BCLK, DIN, GAIN, SD, GND, VIN), plus pins in the two speaker holes (3.5 mm apart, 13 mm from the row, centred on GAIN) that plug into single-pin sockets, so the PCB carries the speaker output to J15. SD open = (L+R)/2 mono.
- **MP1584 module**, fixed 5V: four corner pads on an 8.3 × 13.2 mm grid (not on the 0.1" grid): four single-pin sockets, or solder it flat.
- **Pololu S7V7F5** (3-pin reg09a): 1×3 (VIN, GND, VOUT), 12.4 × 8.9 mm, stands upright.

## Block diagram

```mermaid
flowchart LR
    J1["J1 7.2–7.6V in"] --> F1["F1 5A + Q1 reverse protect<br/>C1 1000µF, D1 TVS"]
    F1 --> VMOT(("VMOT"))
    VMOT --> U1["U1 S7V7F5<br/>+5V_LOGIC"]
    VMOT --> U2["U2 MP1584 buck<br/>+5V_AUDIO"]
    VMOT --> U3["U3 DRV8874<br/>right shoulder"]
    VMOT --> U4["U4 DRV8874<br/>left shoulder"]
    VMOT --> U5["U5 TB6612<br/>eye motor + LEDs"]
    VMOT --> EL["J4 / J7 elbow power"]
    U1 --> ESP["ESP32-S3<br/>DevKitC-1 N16R8"]
    U2 --> AMP["U6 MAX98357A"] --> SPK["J15 speaker"]
    ESP -- "IN1/IN2 PWM, CS" --> U3 & U4
    ESP -- "IN PWM" --> U5
    ESP -- "UART TX 9600" --> EL
    ESP -- "I2S" --> AMP
    MIC["J16 INMP441 (optional)"] -- I2S --> ESP
    SW["Shoulder switches, eye home,<br/>trigger, PIR"] --> ESP
    ESP <-- I2C --> Q["J14 Qwiic: AS5600 eye sensor, INA219, MPU6050"]
```

## Design choices

- **Modules, not bare chips (rev A).** The driver and regulator modules already have their bypass caps, current-sense resistors and thermal copper. Each one sits on 0.1" headers, so a dead driver is a 30-second swap.
- **Three rails.** VMOT is the raw adapter after the fuse. It drives the shoulders, eye motor and elbows directly, as the stock board does. Logic and audio each get their **own regulator**, because a class-D amp on the ESP32's rail would put noise on WiFi and the ADC. Logic uses a **buck-boost** (Pololu S7V7F5) because the adapter sags to ~4.9V during a lift. Audio uses a plain **buck** (MP1584): the amp runs from 2.5 to 5.5V, so a sag only makes it a little quieter.
- **Power entry:** J1 barrel jack → F1 (mini blade fuse, 5A) → Q1, an AO4407A P-MOSFET (SOIC-8, ~15mΩ) as reverse-polarity protection: drain to the fuse, source to VMOT, gate to GND through R26. A reversed plug leaves it off. D1 (SMBJ8.5A) clamps spikes on VMOT, and C1 (1000µF) is the bulk reservoir. Small top-layer pours carry the input current between J1, F1 and Q1.
- **D2 Schottky into the ESP32's 5V pin**, so plugging in USB while the board is powered can't backfeed the regulator (and the other way around).
- **DRV8874 for the shoulders** (bench-tested with a DRV8876; the PCB uses the Pololu DRV8874 carrier). It runs down to 4.5V (the DRV8871 needs 6.5V, and the adapter sags to ~4.9V), has IN/IN control and an analog current output (IPROPI/CS), so the ESP32 can see a stall or a "the arm hit the stop" spike. That covers most of what the INA219 was for. The shoulder motor measured ~2Ω, so starting a lift takes 1.5–1.8A and a stall is 3.5A+: the DRV8876 (1.3A continuous) couldn't start the arm at its stock current limit. The DRV8874 (2.1A continuous, 6A peak) with the limit set around 2.5–3A has the headroom, and the firmware stops on stalls.
- **TB6612 for the head.** Channel A runs the eye motor (one direction, but the H-bridge gives braking). Channel B runs the LEDs (measured: one direction, yellow +, ~2.8V at ~20mA). R3 = 220Ω sets about the stock brightness at full on; PWM dims and flickers.
- **VREF left to the module.** Each DRV8874's VREF isn't tied to 3V3: the carrier's own 10k pull-up to SLP holds it at 3.3V (≈2.9A limit). R24/R25 (not fitted) sit from VREF to GND to lower the limit if needed (10k → 1.65V → ≈1.5A).
- **ADC filtering:** 100nF on CS_R, CS_L and VMON (C12–C14) with the 1k series resistors (and the divider) smooth the readings the bench showed were noisy.
- **Every external input** has a 1k series resistor and a pull resistor. The trigger jack (the only user-facing input) also gets a TVS. The PIR output only reaches ~1.3V on motion (measured), which is too low to read reliably as a digital input on a 3.3V ESP32. So GPIO9 reads it with the **ADC** (it's on ADC1) against a ~0.6V threshold, with a 100k pulldown so an unplugged sensor reads idle. The BAT54S clamp stays as protection.
- **Audio:** MAX98357A (I2S in, 3W class D out, no DAC needed). The INMP441 microphone shares BCLK/WS, so it's one full-duplex I2S bus and costs only one extra GPIO.

## GPIO map

| GPIO | Net | Use |
| --- | --- | --- |
| 1 | VMON | Supply voltage, 47k/22k divider (ADC1) |
| 2 | CS_R | Right shoulder current (ADC1) |
| 4 | CS_L | Left shoulder current (ADC1) |
| 3 | SW_TOP_L | Left shoulder top switch, red–black (rev B; 10k pull-up, LOW = fully up) |
| 5 | SW_SH_R | Right shoulder home switch, yellow–white (rev B: 10k pull-up, LOW = arm down; rev A: 100k pull-down, unreadable) |
| 6 | SW_SH_L | Left shoulder home switch (as GPIO5) |
| 7 | SW_EYE | Eye home switch (10k pull-up) |
| 8 | TRIG | Trigger jack (10k pull-up) |
| 9 | PIR | PIR output, read as analog (ADC1), ~1.3V = motion |
| 10 | I2S_DIN | Microphone data |
| 11, 12 | EYE_M1/2 | TB6612 channel A, eye motor |
| 13, 14 | SH_L_IN1/2 | Left shoulder DRV8874 (PWM) |
| 15, 16 | EYE_L1/2 | TB6612 channel B, eye LEDs |
| 17 | ELBOW_R_TX | UART1 TX, right elbow |
| 18 | ELBOW_L_TX | UART2 TX, left elbow |
| 21 | I2S_WS | I2S word select |
| 38, 39 | SH_R_IN1/2 | Right shoulder DRV8874 (PWM) |
| 40 | I2S_BCLK | I2S bit clock |
| 41, 42 | I2C_SDA/SCL | Qwiic header |
| 43 | SW_TOP_R | Right shoulder top switch (rev B; 10k pull-up, LOW = fully up) |
| 47 | I2S_DOUT | Amp data |
| 48 | — | Onboard RGB LED (status) |

**Changed during layout:** the eye pins moved to 11/12/15/16 (left header, next to the TB6612), the right shoulder to 38/39 and I2C to 41/42 (right header, next to the right driver and the Qwiic port). Every signal now leaves the ESP32 on the side it's going to, which is what let the board route cleanly. The bench sketches (`freddy_power_test`, `freddy_web`, `freddy_head_test`) still use the breadboard pins; the PCB firmware uses this table.

Avoided: strapping pins 0, 45, 46; USB 19, 20; octal PSRAM 35–37; GPIO44 (UART0 RX, driven by the dev board's USB-UART chip). Rev B uses **GPIO3** (a strapping pin only if the JTAG eFuse is burned, which it isn't by default) and **GPIO43** (UART0 TX: the boot ROM prints a few lines there, harmless through the 1k) as inputs for the top switches; the serial console is the native USB port anyway. No GPIOs are left; the Qwiic header is the expansion port.

## Connectors

**Drop-in: Freddy's harness is not modified.** Each harness connection is a short **pre-made JST SM pigtail** (the inline 2.54 mm connectors Freddy already uses) soldered straight into plated pads on the board, and Freddy's original plugs mate with them. Pigtail gender is the opposite of Freddy's ends; pin counts match Freddy's plugs. Pads: 1.2 mm drill, 2.54 mm spacing (20–22 AWG), with a pair of zip-tie holes behind each group for strain relief. Silkscreen next to every pad group: the cable name and Freddy's wire colors. **Mix-ups:** Freddy's own plugs set the sizes, and the head cables and shoulder motors are all 2-pin, so the pigtails are grouped by body part (arm pigtails at each arm end, head pigtails together) and each gets a heat-shrink label. The one harmful swap is the eye LED plug onto a shoulder motor pigtail. Wire colors below are Freddy's, and pin 1 is listed first.

| Ref | Goes to | Pins |
| --- | --- | --- |
| J1 | Adapter | Through-hole 5.5×2.1mm barrel jack, center + (matches the current 7.2V adapter), rated 5A+. The J2 screw terminal was dropped in layout: there wasn't room beside the fuse, and a battery or bigger brick can use a barrel pigtail |
| J3 / J6 | Right / left shoulder motor (cable 1) | 1 OUT1, 2 OUT2 |
| J4 / J7 | Right / left elbow (cable 2) | 1 GND, 2 VMOT, 3 signal. **Colors differ by arm:** right = far black GND, middle black 7V, white signal; **left = far white GND, middle white 7V, black signal** (black is *not* ground on the left) |
| J5 / J8 | Right / left shoulder switches (cable 3) | Two dry contacts. Rev B: 1 top switch (red, R23/R22 1k to GPIO43/3), 2 GND (black), 3 home switch (yellow, R8/R9 1k to GPIO5/6), 4 GND (white). Rev A: 1 +3V3 through 220Ω, 4 not connected (see bring-up results) |
| J9 | Eye home switch (head cable 1) | 1 switch (yellow), 2 GND (white). Unused now the switch is broken; see J14 |
| J10 | Eye LEDs (head cable 2) | 1 LED + (yellow), 2 LED − (white) |
| J11 | Eye motor (head cable 3) | 1 motor (yellow), 2 motor (orange) |
| J12 | Trigger | 3.5mm mono jack: tip = TRIG, sleeve = GND |
| J13 | PIR | 1 VMOT (yellow, power), 2 signal (orange), 3 GND (black). Powered from VMOT, as the stock board does |
| J14 | I2C | JST-SH 4-pin Qwiic on the top edge: GND, 3V3, SDA, SCL. The eye AS5600 (0x36) goes here; INA219 (0x40) and MPU6050 (0x68) can share the bus |
| J15 | Speaker | 2 solder pads (1 +, 2 −), wired from the amp's speaker holes. Cut the speaker's JST-PH plug off and solder its wires straight in, extending them to reach the head. Zip-tie holes behind |
| J16 | INMP441 module (later) | 1×6 female header: 1 VDD (3V3), 2 GND, 3 L/R (GND), 4 WS, 5 SCK, 6 SD. Check against the module's pin order before plugging it in |
| JP1 | Amp gain | 3-pin jumper on the amp's GAIN pin: open = 9 dB (default), to GND = 12 dB, to VIN = 6 dB (15 dB would need 100k to GND) |

## Power budget

| Load | Rail | Typical | Peak |
| --- | --- | --- | --- |
| Shoulder motor, each | VMOT | ~1–2A once moving (estimate: a moving motor draws far less than a stalled one) | ~2.8A (current limit); 3.5A+ unlimited stall |
| Elbow module, each | VMOT | ~0.1A | ~0.5A moving (estimate) |
| Eye motor + LEDs | VMOT | ~0.1A (motor 80–90mA measured, LEDs ~20mA) | ~0.4A (motor start, estimate) |
| ESP32-S3 (WiFi on) | +5V_LOGIC | 0.15A | 0.5A bursts |
| Speaker amp, 3W into 4Ω | +5V_AUDIO | 0.3A | 0.8A |

**Bench results (breadboard, DRV8876, one arm):** a stalled or barely moving shoulder drew 2.1A at 40% and 2.6–2.7A at 70%, and the 7.2V adapter sagged to ~5.0V at 2.7A (about 0.8Ω of source resistance in the adapter and wiring). The arm was weak because the DRV8876 (~0.7Ω) and the breadboard ate about half the voltage; the DRV8874 (~0.2Ω) and real copper fix that.

The stock board lifts both arms at once on the same 4A adapter because its gentle ~3V drive actually reaches the motors, and **moving** motors draw much less than stalled ones. So two arms together should fit the existing adapter once our drive is efficient. The motor copper is sized for **~6A** anyway, so a **7.5V 6A adapter** works as an upgrade (with a barrel jack rated for it). Firmware: don't start both shoulders at full drive at the same instant, and stop on stall (CS readings).

**Fuse:** F1 is a through-hole **mini** blade fuse holder (Keystone 3568). The full-size ATC holder didn't fit beside the barrel jack, so this takes mini blade fuses, not the ATC ones from the Phase 1 breakout. Use 5A with the 4A adapter, 7.5A with a 6A adapter.

## Layout

- 100×100 mm (JLCPCB's cheapest size), 2 layers, 1 oz copper, M3 holes in the corners, rounded corners.
- Cables leave toward the body part they serve. Viewed from the component side with the head end up: head pigtails (J9–J11), the speaker pads (J15) and the Qwiic port on the top edge; left arm (J6–J8) on the left edge; right arm (J3–J5) on the right edge; power (J1, F1), the trigger jack, the PIR pads and the ESP32's USB-C on the bottom edge. Mirror left and right if the board ends up mounted facing the other way.
- Each arm's DRV8874 sits next to its arm's pads with its VIN/OUT column facing them; the TB6612 sits under the head pads; the amp and MP1584 sit top-right.
- The ESP32 runs vertically down the middle, antenna up, USB-C at the bottom edge. A 24×14 mm keep-out (no copper on either layer) sits under the antenna. Most input resistors and filter caps sit **under the ESP32**, between its header rows, next to the pins they serve (JLC solders them; the ESP32 plugs in on top). Their designators are listed on the back silkscreen.
- Routed with Freerouting, then the power tracks were widened wherever there was room: VMOT, the input and the shoulder outputs at 1.0–2.0 mm, the 5V/3V3/GND tracks at 0.5–0.8 mm. GND pours on both layers, stitched with vias, plus small VMOT/input pours around the fuse and Q1. If the arms ever look power-starved, order 2 oz copper: same files, about $10 more.
- Silkscreen: each pad group is labeled with the cable name and Freddy's wire colors; rev B prints every module pin name next to its pad and "CHIP UP" on the dual-row driver modules, so a mirrored module is obvious before power-up. (Rev A only had pin 1 squares and "VIN", "VM", "PWMA" marks.)
- DRC is clean (0 errors, 0 unconnected) and the board matches the schematic (0 parity issues). The remaining warnings are cosmetic silkscreen overlaps.

## Rev A assembly notes

Rev A's TB6612 footprint was drawn from the labeled side, assuming a board with its labels on top (SparkFun). The red clone in hand has its labels on the **bottom**, so on rev A:

- **TB6612: mount it labels-up, chip facing the PCB.** Solder the male headers on a spare module so the pins come out of the **chip** side, then match VM and PWMA to the silkscreen marks. A module with headers the normal way (pins out of the labeled side) plugs in mirrored and puts VM on GND. Chip-down is fine thermally: the eye motor and LEDs draw ~0.1A of its 1.2A rating.
- **DRV8874s: chip-up, the normal way** (pins out of the labeled side). VIN goes in the square pad marked VIN.
- **Dry-fit everything before soldering sockets:** put the female headers on each module, press it into the bare board and compare the module's labels with the silkscreen. Also check the ESP32's row spacing (25.4 mm), the amp's speaker holes against the two single-pin sockets (run wires if they don't line up), and the MP1584's corner labels.

### Rev A bring-up results (board 1, Dec 2026)

Working: power input and protection, both regulators, ESP32, I2C + AS5600, TB6612 head (eye LEDs, eye motor), amp + speaker, both shoulders, both elbows. Faults found were all assembly, none in the copper:

- **Left elbow: wired with black as ground.** On the left arm black is the *signal* (see J4/J7 above). Symptom: J7 SIG idles at ~1V with the elbow plugged in (the elbow finds ground through its signal input), 3.3V unplugged. Fix: far white to pad 1, black to pad 3.
- **Left shoulder: U4 VIN socket joint open.** Looked fine, beeped from pin to pad, but the pad didn't reach VMOT. Re-making that one joint fixed it. Check: module VIN pin beeps to the VMOT test pad.
- **Stray strand across J7 pads 2-3** put 7.2V on the elbow signal line. Tin and trim pigtail wires; check neighbouring pads after each pigtail ([pre-solder test](revA-board-pretest.md), section 7).
- **Shoulder switches (J5, J8) can't be read on rev A.** Cable 3 is two mechanical switches, not a powered sensor: home = yellow–white (closed with the arm down), top = red–black (closed fully up). Rev A powers red through 220Ω and leaves white unconnected, so the home switch has no source and the top switch just shorts pad 1 to GND (harmless, ~15 mA). Rev A runs the shoulders without them: timed moves, current sense for stalls. **Rev A bodge (done on the build):** per arm, a jumper from pad 1 (red) to pad 4 (white) makes yellow read HIGH at home (GPIO5/6, internal pull-down); a wire with a 1 kΩ resistor from pad 1 to GPIO43 (right, the ESP32's TX pin) or GPIO3 (left) reads LOW at the top. Firmware 1.3.0+: set *Shoulder switches* to 1.

- **Right shoulder drives down during boot and USB flashing (open on rev A; fixed in rev B).** Likely GPIO39 (right IN2) has a pull-up at reset while GPIO38 (IN1) doesn't, so the DRV8874 sees "lower" until the firmware starts: a second during an OTA reboot, the whole upload in USB download mode (stalled against the bottom, ~3.5 A). To confirm: in download mode, GPIO39 ≈ 3.3 V and GPIO38 ≈ 0 V. Fix on rev A: 10k from GPIO38 to 3V3, so a booting ESP32 leaves the right driver in brake; optionally 10k pull-ups on GPIO13/14 so the left brakes too. Rev B has all four (R29-R32). Workaround: unplug the motor supply for USB uploads, or update over WiFi.
- **The home switch closes above the bottom.** It rides a cam and stays closed for the lower part of the travel, so it can't mean "at the bottom". The firmware lowers at normal power until it closes, then finishes gently to contact. The top switch is the real top. (Firmware, not hardware: both revisions behave the same.)

### What changed in rev B

Everything rev A taught, in one place:

| Rev A lesson | Rev B |
| --- | --- |
| The TB6612 clone mounts chip-up, but rev A's footprint was mirrored | Footprint fixed; "CHIP UP" printed on the dual-row modules |
| Only pin 1 squares on the silkscreen made modules easy to misplace | Every module pin named next to its pad |
| The left elbow's colors are swapped (black is the signal) | Each arm's elbow wire colors printed by J4/J7 |
| Cable 3 is two dry contacts, which rev A can't read without a bodge | White and black to GND; yellow (home) and red (top) each to a GPIO through 1k, with 10k pull-ups. GPIO5/6 home, GPIO43/3 top. Firmware: *Shoulder switches* = 2 |
| The right shoulder drives into its stop while the ESP32 boots or flashes | 10k pull-ups on all four shoulder driver inputs (R29-R32), so both shoulders brake until the firmware takes over |

Not changed, but worth knowing:
- GPIO43 (right top switch) is the ESP32's UART0 TX. The boot ROM prints there briefly, harmless through the 1k, and the firmware refuses to build unless *USB CDC On Boot* is enabled, so the serial console never uses it.
- The amp's gain jumper (JP1) ships open at 9 dB. Close it to GND for 12 dB if Freddy is too quiet.

## Open questions

1. **Cable 3 white wire.** Solved: it's the home switch's other side (see bring-up results).
2. **Elbow current.** Not measured yet. Add an INA219 on J14 during bring-up to log it.

## KiCad project

Open `hardware/controller/kicad/freddy-controller.kicad_pro` in KiCad 9 or 10 (Arch: `sudo pacman -S kicad kicad-library kicad-library-3d`). The project carries its own symbol and footprint libraries (`freddy.kicad_sym`, `freddy.pretty`) for the modules and pigtail pads. The generator writes KiCad 9 files; KiCad 10 upgrades them when you open the project, which is harmless (commit the upgraded files or not, either way).

Regenerating needs KiCad 9 (its Python module), Java 21+ and the [Freerouting 2.1 jar](https://github.com/freerouting/freerouting/releases). Freerouting is randomised, so `route.py` tries up to eight times and keeps the first fully connected result; each run gives a slightly different (equally valid) layout.

**Don't hand-edit the generated files** if you want to keep regenerating: change [`tools/kicad/design.py`](../tools/kicad/design.py) and rebuild. Hand edits in KiCad are fine too, but the next regeneration overwrites them.

```bash
cd tools/kicad
python3 gen_footprints.py      # custom footprints
python3 gen_schematic.py       # schematic + symbol library
python3 gen_pcb.py             # placed, unrouted board
python3 route.py ~/freerouting-2.1.0.jar   # autoroute, widen power tracks, pours, stitching
python3 gen_fab.py             # gerbers, JLC BOM/CPL, CSVs, schematic PDF, renders, STEP
python3 gen_enclosure.py       # OpenSCAD enclosure + STLs
```

### Ordering from JLCPCB

1. Upload the gerbers zip (`revA/` for the board as ordered, `fab/freddy-controller-revB-gerbers.zip` once rev B is ready). Defaults are fine: 2 layers, 1.6 mm, HASL, any colour. 5 boards.
2. Turn on **PCB Assembly** (top side, Economic). Upload `fab/jlc_bom.csv` and `fab/jlc_cpl.csv`. The BOM has values and part numbers but no LCSC numbers, so JLC's matcher will ask you to confirm each line: pick the basic-part 0805 resistors and capacitors it suggests, and search the MPN for the rest (SS34, SMBJ8.5A, AO4407A, BAT54S, ESD5Z3V3, PJ-320D, SM04B-SRSS-TB). Check the rotation preview, especially Q1, D1–D4 and J14.
3. Everything through-hole is yours to solder: the module sockets, J1, F1, the electrolytics, JP1, J16, and the pigtails.

## Enclosure

![Enclosure](../hardware/controller/renders/enclosure.png)

A two-part printed box, split just above the PCB: a shallow base (floor, standoffs, walls 2.5 mm above the board) and a deep lid that holds the height for the tall parts. Each cable lies in a shallow notch in the base rim and the lid's matching notch closes down over it, leaving a 4.5 mm window, so the walls stay solid between openings and the cables get clamped (strain relief on top of the zip ties). The barrel jack, USB-C and trigger jack get their own windows. The board drops in with the pigtails already soldered: lay each cable in its notch and put the lid on. The lid has vents over the drivers and the TB6612 and recessed labels (HEAD, LEFT ARM, RIGHT ARM, 7.2V, USB, TRIG, PIR); mounting ears on the base take screws into Freddy. The underside carries a recessed teddy bear and "Freddy 2.0 / by Tombatron" ([render](../hardware/controller/renders/enclosure_bottom.png)); it prints face-down on the bed, so it comes out crisp. A line-art portrait ([baby_face.svg](../hardware/controller/enclosure/baby_face.svg)) can go on the lid: set `face = true` in the .scad (`face_at` and `face_h` move and size it); it's off by default.

- About 106 × 106 × 38 mm outside, plus the mounting ears. Inside clearance above the PCB is 26 mm: the tallest parts are the upright S7V7F5 (~23.5 mm on its socket) and C1 (use a 10×16 or 10×20 mm can).
- Four **M3×20** screws go up from underneath, through the base standoffs (6 mm) and the PCB's corner holes, into posts in the lid (self-tapping, or switch `screw_pilot` to 4.0 for heat-set inserts). The posts clamp the board against the standoffs, so the same four screws hold the board and close the box.
- `freddy_enclosure.scad` is parametric: wall thickness, clearances, notch positions and vents are named lists at the top. Render a part with `openscad -D 'part="base"' -o base.stl freddy_enclosure.scad`.
- Print the first one at home in PETG to check fit; order the final from JLC3DP in nylon (MJF PA12) if you want it tough.

## Next steps

1. When the DRV8874s arrive: CS to GND ≈ 2.49k on each.
2. When rev A arrives: dry-fit every module (see [Rev A assembly notes](#rev-a-assembly-notes)), print the enclosure and check the fit against the bare PCB.
3. Bring-up: follow the [rev A bring-up checklist](revA-bringup.md). Anything it finds goes into rev B.
