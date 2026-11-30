# Case parts list (version 2, round puck)

Everything needed to put the speedometer in its case. "Have" = the owner already has it
(Nov 2026). Sizes from `case.scad` and NOTES.md.

## Printed parts (`case/stl/`)

| Qty | Part | File | Material | Notes |
| --- | --- | --- | --- | --- |
| 1 | Front shell (tub) | `speedometer-case-tub.stl` | ASA or PETG (PLA for a trial) | Screen face down on the bed. No supports. |
| 1 | Carrier plate | `speedometer-case-carrier.stl` | same | Flat side down. |
| 1 | Back lid | `speedometer-case-lid.stl` | same | Outside face down. |
| 1 | Screen gasket | `speedometer-case-screengasket.stl` | TPU (flexible) | 1 mm ring between the screen glass and the front wall. Optional for a trial. |
| 1 | Lid gasket | `speedometer-case-lidgasket.stl` | TPU (flexible) | Sits in the groove on the tub's rim. Optional for a trial (or use 1.5 mm silicone cord, about 25 cm). |
| 2 | Push-buttons (RST, BOOT) | `speedometer-case-buttons.stl` (both in one file) | PETG/ASA, or TPU for a softer press | Stand them on the small tip (as in the file). No supports: the collar's underside is 45°. Put them in the holes **from the inside** before the board goes in. |
| (1) | Fit test | `speedometer-case-fittest.stl` | anything | Front 12 mm of the tub, to check the board fit first. |

## Screws, inserts and mount

| Qty | Part | Where | Have? |
| --- | --- | --- | --- |
| 4 | M3 heat-set insert, M3 × 4 × 4.2 (3DZWMAN kit) | Tub ears (hole Ø 4.0 × 5 deep) | Have |
| 4 | **M3 × 8 socket-head (Allen) screw** | Lid to tub. 8 mm, not 10 mm (10 bottoms out) | Have M3 screws: check length |
| 4 | M4 heat-set insert, M4 × 5 × 5 (kit) | Lid, pressed in from the outside (hole Ø 4.7 × 6 deep) | Have |
| 4 | **M2 × 6 socket-head screw** | Carrier plate to the board's 4 brass inserts | **Buy** |
| 1 | Mount with an **AMPS** hole pattern (30 × 38 mm), e.g. a RAM 1" ball base or a handlebar clamp | Bolts to the lid's M4 inserts | Buy (choose your mount) |
| 4 | **M4 screws** for the mount, length = mount base thickness + about 4 mm | Into the lid's M4 inserts | Buy with the mount (many AMPS kits come with #8 screws, which don't fit M4 inserts) |

## Inside the case

| Qty | Part | Notes |
| --- | --- | --- |
| 1 | Waveshare ESP32-S3-Touch-AMOLED-1.43 | Have |
| 1 | Beitian BE-880 GPS | Have. Ceramic (white) side facing up, out of the pod top |
| 1 | 3.7 V 1000 mAh 803040 LiPo with protection board | Have. 42.3 × 30.0 × 7.7 mm |
| 1 | microSD card (4–32 GB) | For ride recording (next firmware step) |
| ~10 × 10 cm | Foam sheet, about 1.5 mm (EVA or neoprene, adhesive back is handy) | One layer in front of the battery, one behind it |
| a little | Hot glue or silicone | Holds the battery plug (it has no latch) and the BAT pin wire |
| | Wires, 1.27 mm pin header, heat-shrink | Already used for the wiring (see `docs/wiring.html`) |

## Openings and covers

| Qty | Part | Notes |
| --- | --- | --- |
| 1 | USB-C cable | Plugs straight in through the 13 × 7.5 mm bottom opening: check its plug body fits |
| 1 | USB-C rubber dust plug | Covers the port when unplugged (rain) |
| (2) | Small rubber caps, about 4 mm | Only if you don't use the printed push-buttons |
| 1 | M5 adhesive pressure vent (Gore-style), optional | Over the vent hole on the left side; or a dab of silicone to seal it |

## Tools

Soldering iron (also for the heat-set inserts, with an insert tip), 2.5 mm and 1.5 mm Allen
keys (M3 and M2 socket heads), 3 mm Allen key or driver for the M4 mount screws, a
paperclip for BOOT/RST.
