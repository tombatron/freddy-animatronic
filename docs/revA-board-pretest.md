# Rev A: testing a board before soldering anything

Every check here is on the board as JLC shipped it (SMD parts only), power off, nothing plugged in. It takes about 30 minutes and proves every trace before a single joint is made. Generated from the rev A board file (`fc6a893`), so the pad lists match the copper.

Names are what's printed on the modules and the silkscreen: "ESP32 GPIO18" is the socket hole under the pin labeled 18; "U4 IN1" is the hole under U4's IN1 pin, and so on. Meter: **beep** = continuity mode; **Ω** = ohms (2000 range unless noted); **diode** = diode mode.

Mark each box as you go. Anything that fails: stop and photograph it.

## 1. Shorts between rails (Ω, expect OL or a slow climb, never ~0)

Black probe on the GND test pad for the first column.

- [ ] VMOT pad to GND
- [ ] 3V3 pad to GND
- [ ] 5V pad (logic) to GND
- [ ] U2 OUT+ (5V audio) to GND
- [ ] U1 VOUT to GND
- [ ] J1 square pad (input) to GND
- [ ] VMOT to 3V3
- [ ] VMOT to 5V pad
- [ ] VMOT to U2 OUT+
- [ ] 3V3 to 5V pad
- [ ] 3V3 to U2 OUT+
- [ ] 5V pad to U2 OUT+

## 2. Polarity (diode)

- [ ] D1: red GND, black VMOT → ~0.5–0.7; swapped → OL
- [ ] Q1: fuse in (or F1 bridged), red J1 square pad, black VMOT → ~0.5; swapped → OL (discharge C1 first if it reads 0)
- [ ] D2: red U1 VOUT, black 5V pad → ~0.15–0.35; swapped → OL

## 3. Power reaches every socket (beep)

- [ ] VMOT pad to: U3 VIN, U4 VIN, U5 VM, U1 VIN, U2 IN+, J4 pad 2, J7 pad 2, J13 pad 1
- [ ] 3V3 pad to: ESP32 3V3 (both), U3 SLP, U3 PMODE, U4 SLP, U4 PMODE, U5 VCC, U5 STBY, U5 PWMA, U5 PWMB, J16 pad 1
- [ ] 5V pad to: ESP32 5V
- [ ] U2 OUT+ to: U6 VIN
- [ ] GND pad to: ESP32 GND (all 4), U3 GND (×3) and IMODE, U4 GND (×3) and IMODE, U5 GND (×3), U6 GND, U1 GND, U2 IN− and OUT−, J4 pad 1, J7 pad 1, J5 pad 2, J8 pad 2, J9 pad 2, J13 pad 3, J1 both round pads

## 4. Signals: ESP32 to modules (beep)

| ESP32 | goes to |
| --- | --- |
| GPIO38 | U3 IN1 |
| GPIO39 | U3 IN2 |
| GPIO13 | U4 IN1 |
| GPIO14 | U4 IN2 |
| GPIO11 | U5 AIN1 |
| GPIO12 | U5 AIN2 |
| GPIO15 | U5 BIN1 |
| GPIO16 | U5 BIN2 |
| GPIO21 | U6 LRC, J16 pad 4 |
| GPIO40 | U6 BCLK, J16 pad 5 |
| GPIO47 | U6 DIN |
| GPIO10 | J16 pad 6 |

- [ ] all rows beep

## 5. Signals through a resistor (Ω, in circuit)

| From | To | Expect |
| --- | --- | --- |
| ESP32 GPIO17 | J4 pad 3 (R elbow SIG) | ~1.0 k |
| ESP32 GPIO18 | J7 pad 3 (L elbow SIG) | ~1.0 k |
| ESP32 GPIO5 | J5 pad 3 (R switch SW) | ~1.0 k |
| ESP32 GPIO6 | J8 pad 3 (L switch SW) | ~1.0 k |
| ESP32 GPIO7 | J9 pad 1 (eye switch) | ~1.0 k |
| ESP32 GPIO2 | U3 CS | ~1.0 k |
| ESP32 GPIO4 | U4 CS | ~1.0 k |
| 3V3 pad | J5 pad 1 (R switch power) | ~220 |
| 3V3 pad | J8 pad 1 (L switch power) | ~220 |
| U5 BO1 | J10 pad 1 (eye LED +) | ~220 |
| ESP32 GPIO1 | VMOT pad | ~47 k |
| ESP32 GPIO1 | GND | ~22 k (may climb a little: C14) |
| ESP32 GPIO42 / GPIO41 | 3V3 | ~4.7 k each (I2C pull-ups) |
| ESP32 GPIO42 / GPIO41 | J14 pins 4 / 3 | beep |

- [ ] all rows read as expected

## 6. Signals: modules to connectors (beep)

- [ ] U3 OUT1 → J3 pad 1, U3 OUT2 → J3 pad 2
- [ ] U4 OUT1 → J6 pad 1, U4 OUT2 → J6 pad 2
- [ ] U5 AO1 → J11 pad 1, U5 AO2 → J11 pad 2
- [ ] U5 BO2 → J10 pad 2
- [ ] U6 SPK+ → J15 +, U6 SPK− → J15 −
- [ ] U6 GAIN → JP1 middle pin

## 7. No neighbours touching (beep, expect silence)

Check each pad against the pad next to it:

- [ ] J3, J6 (shoulder motors): pad 1 to pad 2
- [ ] J4, J7 (elbows): 1 to 2, 2 to 3
- [ ] J5, J8 (switches): 1 to 2, 2 to 3, 3 to 4
- [ ] J9, J10, J11, J15: pad 1 to pad 2
- [ ] J13 (PIR): 1 to 2, 2 to 3

Repeat this section **after soldering each pigtail**: a single stray strand is enough to break it (it did on the first board).

## 8. Pigtail prep, before they go near the board

- [ ] Mate each pigtail with its Freddy plug and map every pigtail wire to Freddy's wire by continuity. Write the map down; don't trust colors. On the left elbow, **black is signal, not ground** (far white is ground).
- [ ] Tin every wire end, trim to ~2 mm, no loose strands.
- [ ] Solder one pigtail, re-check section 7 for that connector, then test that function with `freddy_pcb_test` before the next one.

## 9. Build order

Sockets and power parts first, then repeat sections 1–3 (solder bridges show up there). Then modules one at a time per [the bring-up checklist](revA-bringup.md), and pigtails one at a time per section 8.
