# Scanner board v3: parts and assembly

Version 3 is for the three-roller feeder. It drives the lift stepper and two N20 motors with encoders. Boards v1 and v2 do not fit this machine or its code: the drivers, plugs and pins are different.

Single-layer board, 90 x 80 mm, 1.6 mm FR4. Copper is on the bottom, parts go on the top.

| Mark | Part | Qty |
|---|---|---|
| U1 | ESP32-S3-DevKitC-1 N16R8, plus 2 female headers, 1 x 22, 2.54 mm | 1 |
| U2 | DRV8825 module with heatsink, plus 2 female headers, 1 x 8, 2.54 mm | 1 |
| U3 | TB6612FNG module, SparkFun pin order (ROB-14451), plus 2 female headers, 1 x 8, 2.54 mm | 1 |
| PS1 | R-78E5.0-1.0 converter (or another 5 V, 1 A type with pins IN, GND, OUT) | 1 |
| D1 | 1N5819 Schottky diode | 1 |
| C1, C3 | 100 uF, 35 V electrolytic, 8 mm wide, 3.5 mm leads | 2 |
| C4 | 100 nF ceramic, 5 mm leads | 1 |
| R1, R3, R4, R6, R8 | 10 k, 1/4 W | 5 |
| R5 | 270 ohm, 1/4 W | 1 |
| R7 | 33 k, 1/4 W | 1 |
| R9 | 100 ohm, 1/4 W | 1 |
| RV1 | 10 k trimmer, 25 turns, 3296W type | 1 |
| J1, J2 (12V IN, STOP) | 2-way screw terminal, 5.08 mm | 2 |
| LIFT MOTOR, DOUBLE | JST XH 4-pin, 2.5 mm | 2 |
| FORWARD MOTOR, REVERSE MOTOR | JST XH 6-pin, 2.5 mm | 2 |
| TOP SW, BOT SW | JST XH 2-pin | 2 |
| BOND | JST XH 3-pin | 1 |
| W1 to W5, L1 to L6 | Wire links, insulated, 0.6 mm wire | 11 |

## Order of work

1. Print at 100 % ("actual size"). The outline must measure 90 x 80 mm on paper.
   For toner transfer, print `print_copper_toner_transfer_1to1.pdf` as it is. It is already the right way round.
   For UV film, check which way your film faces before you expose it.
2. Drill: 0.8 mm for resistors and capacitors, 1.0 mm for headers, connectors, links and PS1, 1.1 mm for D1, 1.3 mm for screw terminals, 3.2 mm for corners.
3. Fit the eleven wire links first. L2, L3 and L6 sit under the TB6612FNG, so keep them flat on the board. Then fit the resistors (four sit under the ESP32), D1 (stripe at K, also under the ESP32), C4, headers, connectors, PS1 and the big capacitors (+ as marked).
4. The ESP32 has two sets of holes on its right side, 22.86 mm and 25.4 mm from the left row. Hold your board over them, then solder the header into the set that matches.
5. Without the ESP32 and drivers fitted, connect 12 V. Check for 5 V between the K end of D1 and GND (about 4.6 to 5 V). Only then unplug, and fit the modules.
6. Check the names on your TB6612FNG module against the board before you fit it: VM, VCC, GND, A01, A02, B02, B01, GND on one side and PWMA, AIN2, AIN1, STBY, BIN1, BIN2, PWMB, GND on the other. Some makers use another order, and a wrong one is destroyed at power on.

## The two N20 motor connectors

| Pin | FORWARD MOTOR | REVERSE MOTOR |
|---|---|---|
| 1 | Encoder A | Motor M2 |
| 2 | Encoder B | Motor M1 |
| 3 | Encoder +, 3.3 V | Encoder - (G) |
| 4 | Encoder - (G) | Encoder +, 3.3 V |
| 5 | Motor M1 | Encoder A |
| 6 | Motor M2 | Encoder B |

The two are **not** the same, because one order for both would not fit on a single copper layer. Label both plugs. Swapped plugs put 12 V on the encoder.
Follow the names printed on the motor's own small board. Wire colours and their order differ between makers.

## The BOND connector

Pin 1 is G, pin 2 is LED and pin 3 is OUT. On board v2 the order was LED, OUT, G.

## The DOUBLE connector

| Pin | Goes to |
|---|---|
| 1 OUT | Phototransistor, long leg (emitter) |
| 2 LED | Infrared LED, long leg |
| 3 3V | Phototransistor, short leg (collector) |
| 4 G | Infrared LED, short leg |

Check the legs in the datasheet of the parts you buy. **Label this plug.** It has the same shape as the lift motor plug, and that connector destroys the LED and the phototransistor.

## Ordering it from a factory

Send `scanner_gerbers.zip`. Ask for 1 layer, bottom copper, 1.6 mm, component side text.

## Fitting it in the machine

Fix the board to the rear panel with four M3 x 6 screws. Longer ones come through the panel. Parts can stand up to 26 mm above the board.
