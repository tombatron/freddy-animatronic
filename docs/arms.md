# Arms

Each arm has a shoulder (plain DC motor plus a switch) and an elbow (a smart serial servo). Both arms are wired identically.

![Arm wiring, inferred](../schematics/arm_wiring_inferred.svg)

## Shoulder motor (cable 1)

- Winding resistance **~1.7–2 Ω measured** (including meter leads), so stall is 3.5A or more at 7.2V. Even the stock ~3V lift starts at ~1.5–1.8A. (Earlier docs estimated ~4 Ω.)
- Reversing H-bridge. Both arms use the same polarity: black is + while lifting (confirmed on the left arm with a meter: about +3 to +4.5V black-to-red during the stock lift):

| Move | Row 1 (black) | Row 2 (red) | Duration (stock) |
| --- | --- | --- | --- |
| Lift | ~4.4–5.5V | ~2.6V | about 4 s |
| Lower | ~0.3–0.5V | ~4.2V | about 2 s |

- The stock lift puts only about **3V across the motor** (row 2 is held around 2.6V, not 0V), so it lifts slowly and sounds labored. That's intentional. Lowering gets full drive.
- The gearbox doesn't back-drive, so the arm holds its position with power off.

![Right arm run](images/right_arm_run1.png)

## Shoulder switches (cable 3)

Two plain mechanical contacts (found with a meter during PCB bring-up, Dec 2026):

| Switch | Wires | Closed when |
| --- | --- | --- |
| Home | yellow – white | arm down |
| Top | red – black | arm fully up |

What the stock board showed on them: red steady 3.45V, black 0V, yellow 0V at home and 3.45V once raised, white always 0V. So it grounded white and pulled yellow up (home switch), and pulled red up against black (the top switch, which a stock show never reaches).

**Stock logic:** lift until yellow goes high, keep driving about 1.2 s more, hold, then lower until yellow goes low. After a power cut the arm re-homes.

The shoulder has **no continuous position feedback**. Custom firmware can do timed lifts with re-homing, using the switch as a landmark. For true angle control, add a tilt sensor (MPU6050) on the upper arm. See [phase2-plan.md](phase2-plan.md).

## Elbow (cable 2)

The elbow is a self-contained servo module: power, ground and a one-way 9600-baud serial line. Full details are in [elbow-protocol.md](elbow-protocol.md).

| Elbow | Device ID | Range | Home | Stock board used |
| --- | --- | --- | --- | --- |
| Right | 01 | −700 to 350 (servo stops near −675; firmware limits it to 290) | −700 | −700 to 200 |
| Left | 01 | −700 to 550 (firmware uses −690 to −120: further in it hits a stop and the servo releases) | −690 | not captured |

Both elbows answer to ID 01. The board tells them apart by **which wire** it talks on, so a controller needs one transmit pin per elbow.

Ranges were found with `freddy_left_test` (`x` command): it steps outward from 0 and watches the 7.6V rail for the dip a moving motor causes, stopping when two steps in a row get no response. On the left arm there's a large current spike near 500, which may be the arm meeting a physical stop. Treat the top end with care.

![Right arm, elbow marked](images/right_arm_run2.png)

The shaded band marks a button held while the elbow moved. No motor drive appears on any wire, only the serial line activity on row 5, which is how the serial module was discovered.
