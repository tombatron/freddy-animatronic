# Rev A bring-up checklist

Work top to bottom and stop at the first thing that's off. Use the four test pads by the antenna keepout (GND, 3V3, 5V, VMOT) wherever you can. Each step adds one thing, so if something smokes, you know what did it.

## 1. Unpowered, bare board (SMD parts only)

For a full trace-by-trace check before soldering, see [testing a board before soldering](revA-board-pretest.md).

- [ ] Look over it: no bridges, tombstones or missing parts. R24, R25 empty (not fitted on purpose).
- [ ] Resistance to GND, meter on ohms. None should read near 0Ω:
  - VMOT (with C1 fitted it starts low and climbs as the cap charges; that's fine)
  - 5V pad, 3V3 pad
- [ ] Diode mode, polarity of the parts the photos can't show:
  - **D1 (TVS):** red on GND, black on VMOT → ~0.6 V. Reversed → OL. A backwards D1 shorts the supply.
  - **Q1 (reverse-polarity FET):** red on F1's clip on the Q1 side, black on VMOT → ~0.5 V (body diode). Reversed → OL.
  - **D2 (Schottky):** red on U1's VOUT pad, black on the 5V pad → ~0.2–0.3 V. Reversed → OL.

## 2. Dry fit (see [rev A assembly notes](phase2-pcb.md#rev-a-assembly-notes))

- [ ] Each module on its female headers, pressed into the bare board, labels checked against the silkscreen.
- [ ] **TB6612: labels up, chip facing the PCB** (rev A footprint is mirrored). VM and PWMA land on their silkscreen marks.
- [ ] DRV8874s chip-up, VIN in the square pad.
- [ ] ESP32 rows fit (25.4 mm), USB-C at the board edge.
- [ ] Amp speaker pins line up with their two sockets; MP1584 corners match.

## 3. Solder the through-hole parts

- [ ] Sockets for every module.
- [ ] J1 barrel jack, F1 fuse holder, J12 trigger jack.
- [ ] Electrolytics C1–C5: long leg (+) in the pad marked +. Stripe (−) on the shaded half.
- [ ] Pigtails, with zip ties through the slots.
- [ ] Repeat the step 1 resistance checks (catches solder bridges on the new joints).

## 4. Power, no modules

- [ ] 5A mini blade fuse in F1. Adapter in.
- [ ] VMOT ≈ adapter voltage (7–8 V unloaded).
- [ ] 5V and 3V3 pads ≈ 0 V (no regulators yet).
- [ ] Q1, D1, fuse holder: cold to the touch after a minute.

## 5. Regulators, one at a time (adapter unplugged while inserting)

- [ ] **U1 S7V7F5 (logic):** 5V pad ≈ 4.7–4.8 V (5.0 V minus D2's drop).
- [ ] **U2 MP1584 (audio):** measure its output **before** fitting the amp. If it's an adjustable module, trim it to 5.0 V.
- [ ] Nothing warm after a minute.

## 6. ESP32

- [ ] Adapter unplugged, ESP32 in, USB only: the ESP32 boots, and U1's VOUT pad stays ≈ 0 V (D2 blocks backfeed).
- [ ] USB unplugged, adapter in: ESP32 boots, 3V3 pad ≈ 3.3 V.
- [ ] Both connected: no change, nothing warm.
- [ ] Flash [`freddy_pcb_test`](../firmware/freddy_pcb_test/): the RGB LED (GPIO48) blinks green once a second, and VMOT on the page matches the meter.

## 7. Subsystems, one at a time (adapter off while inserting a module)

All from the `freddy_pcb_test` page. For the full eye positioning test, flash `freddy_head_web` with `USE_PCB_PINS 1`.

- [ ] **I2C:** AS5600 on the Qwiic port (J14) shows up at 0x36.
- [ ] **TB6612 + head:** eye LEDs (J10) dim and flicker; eye motor (J11) runs.
- [ ] **Right DRV8874 + right shoulder:** short low-duty pulses first. The CS reading rises with load; the shoulder switch (J5) reads.
- [ ] **Left DRV8874 + left shoulder:** same, plus J8.
- [ ] **Elbows (J4, J7):** home and move.
- [ ] **Amp + speaker:** a test tone plays; WiFi still connects with audio on.
- [ ] **Inputs:** trigger jack (J12), PIR (J13) motion reading on the ADC.
- [ ] Both shoulders together under load: VMOT sag and fuse OK.

Anything that fails or needs a bodge goes into the rev B list in [phase2-pcb.md](phase2-pcb.md).
