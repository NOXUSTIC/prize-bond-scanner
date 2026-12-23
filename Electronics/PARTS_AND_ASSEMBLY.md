# Scanner board: parts and assembly

Single-layer board, 90 x 80 mm, 1.6 mm FR4. Copper is on the bottom, parts go on the top.

| Mark | Part | Qty |
|---|---|---|
| U1 | ESP32-S3-DevKitC-1 N16R8, plus 2 female headers, 1 x 22, 2.54 mm | 1 |
| U2, U3 | DRV8825 module with heatsink, plus 4 female headers, 1 x 8, 2.54 mm | 2 |
| PS1 | R-78E5.0-1.0 converter (or another 5 V, 1 A type with pins IN, GND, OUT) | 1 |
| D1 | 1N5819 Schottky diode | 1 |
| C1, C2, C3 | 100 uF, 35 V electrolytic, 8 mm wide, 3.5 mm leads | 3 |
| C4 | 100 nF ceramic, 5 mm leads | 1 |
| R1, R2, R3, R4, R6, R8 | 10 k, 1/4 W | 6 |
| R5 | 270 ohm, 1/4 W | 1 |
| R7 | 33 k, 1/4 W | 1 |
| J1, J2 (12V IN, STOP) | 2-way screw terminal, 5.08 mm | 2 |
| LIFT MOTOR, FEED MOTOR | JST XH 4-pin, 2.5 mm | 2 |
| TOP SW, BOT SW | JST XH 2-pin | 2 |
| BOND | JST XH 3-pin | 1 |
| W1 to W5 | Wire links, insulated, 0.6 mm wire | 5 |

## Order of work

1. Print at 100 % ("actual size"). The outline must measure 90 x 80 mm on paper.
   For toner transfer, print `print_copper_toner_transfer_1to1.pdf` as it is. It is already the right way round.
   For UV film, check which way your film faces before you expose it.
2. Drill: 0.8 mm for resistors and capacitors, 1.0 mm for headers, connectors, links and PS1, 1.1 mm for D1, 1.3 mm for screw terminals, 3.2 mm for corners.
3. Fit the five wire links first, then resistors (four sit under the ESP32), D1 (stripe at K), C4, headers, connectors, PS1 and the big capacitors (+ as marked).
4. The ESP32 has two sets of holes on its right side, 22.86 mm and 25.4 mm from the left row. Hold your board over them, then solder the header into the set that matches.
5. Without the ESP32 and drivers fitted, connect 12 V. Check for 5 V between the K end of D1 and GND (about 4.6 to 5 V). Only then unplug, and fit the modules.

## Ordering it from a factory

Send `scanner_gerbers.zip`. Ask for 1 layer, bottom copper, 1.6 mm, component side text.

## Fitting it in the machine

Fix the board to the rear panel with four M3 x 6 screws. Longer ones come through the panel. Parts can stand up to 26 mm above the board.
