# Prize Bond Scanner

A desktop machine that feeds prize bonds one at a time so a phone can read each serial number. It holds up to 500 bonds. An ESP32-S3 moves and counts them, and the phone controls it over Bluetooth.

> **Status: design stage.** The machine has not been built yet, and feeding still needs a test with real bonds. There is no phone app yet. For now you control it from a Bluetooth test app.

[Read the full documentation](Prize%20bond%20scanner%20documentation.pdf) (PDF, 18 pages)

[Watch the full process animation](scanner_full_process.mp4) (105 seconds, 59 MB). It still shows the older machine, with five rollers and one lift screw.

![The three-roller feeder](Electronics/three_roller_feeder.png)

## How it works

1. The lift raises the pile until the top bond reaches the pickup roller. One motor and one belt turn two lead screws, one on each side.
2. The phone reads the serial number and sends `ADVANCE`.
3. The pickup and forward rollers push the top bond out. A lower roller turns backwards and pushes a second bond back. A torque limiter lets it give way to a single bond.
4. If two still come together, a light detector is meant to notice it. The forward roller then holds the first bond, and the lower roller pulls the second one back until it no longer touches it. If that fails, nothing is counted, both bonds go back and the machine tries again slower, up to three times.
5. The sensor counts the bond when it sees the gap behind it, and two rubber rings push it into the tray.
6. The lift rises again, ready for the next bond.

Each roller grips the bonds with six rubber O-rings that sit in grooves.

![The lift with two screws](Electronics/two_screw_lift.png)

## What is in this repo

| Path | Contents |
|---|---|
| [Documentation](Prize%20bond%20scanner%20documentation.pdf) | Design, parts, assembly, use and troubleshooting |
| [COMPONENTS_LIST.csv](COMPONENTS_LIST.csv) | Every part to buy or print, with print settings |
| [STEP files](STEP%20files) | The whole machine (open and folded) and each printed part |
| [Electronics](Electronics) | PCB, Gerbers, wiring diagram and board guide |
| [Electronics/esp32_code](Electronics/esp32_code) | Firmware and its guide |

## The board

Single layer, 90 x 80 mm, 1.6 mm FR4. Parts go on the top and copper is on the bottom.

| Top | Bottom copper |
|---|---|
| ![Board top](Electronics/board_top.png) | ![Board bottom copper](Electronics/board_bottom_copper.png) |

## Build steps

### 1. Get the parts

Use [COMPONENTS_LIST.csv](COMPONENTS_LIST.csv). Buy the torque limiter first and measure it, because sizes differ. The two T8 lead screws must move **2 mm per turn**. The common 8 mm type looks the same but does not work.

### 2. Print the plastic parts

Measure a real bond and a loose pile of 500 first. The body is sized for 160 x 100 mm bonds in a pile about 80 mm tall, and both sizes are guesses. If yours differ, change the design before you print.

Print parts 01 to 22 from [STEP files](STEP%20files) in PETG. The walls and infill for each part are in the components list.

### 3. Make the board

- **Order it:** send [scanner_gerbers.zip](Electronics/scanner_gerbers.zip) to a factory. Ask for 1 layer, bottom copper, 1.6 mm, component side text.
- **Make it yourself:** print the [copper](Electronics/print_copper_toner_transfer_1to1.pdf) at 100 %. The outline must measure 90 x 80 mm on paper.

### 4. Solder and test the board

Follow [PARTS_AND_ASSEMBLY.md](Electronics/PARTS_AND_ASSEMBLY.md). Test the 5 V supply **before** you fit the ESP32 and the motor drivers.

### 5. Put the machine together

Follow "Building it" in the [documentation](Prize%20bond%20scanner%20documentation.pdf), from page 11. It covers the lift, the roller unit and the final assembly. Both lift nuts must sit at the same height, so that the plate is level. Use [00_whole_machine_open.step](STEP%20files/00_whole_machine_open.step) to see where each part goes.

Fix the board to the rear panel with four M3 x 6 screws. Longer ones come through the panel.

The bond sensor sits in the paper guide, facing up:

![Bond sensor close up](Electronics/sensor_position_2_close.jpg)

The two-bond detector shines infrared light through each bond:

![Two-bond detector](Electronics/sensor_position_3_two_bond_detector.png)

### 6. Wire it

Follow the [wiring diagram](Electronics/wiring_diagram.pdf). Before you switch on:

- Check + and - at the `12V IN` terminal. The board has no protection against reversed power.
- Label the FORWARD and REVERSE motor plugs. Their pins are in a different order.
- Fit both driver modules the right way round. A backwards one is destroyed at power on.
- Set the lift driver's current limit. Start near 0.1 V VREF and do not go above 0.35 V (0.7 A).

### 7. Load the firmware

1. Unplug the 12 V adapter before you connect USB.
2. In [Config.h](Electronics/esp32_code/BondScanner/Config.h), change `PHONE_PIN` and set `BOND_LENGTH_MM` to your real bond. The PIN in this repo is public, so do not keep it.
3. Upload `BondScanner.ino` from the Arduino IDE. The board settings are in [HOW_TO_USE.md](Electronics/esp32_code/HOW_TO_USE.md).

### 8. Set up and try it

Follow section 3 of [HOW_TO_USE.md](Electronics/esp32_code/HOW_TO_USE.md) with no bonds loaded and no hands inside. It checks the motor directions and the stop button, then calibrates both sensors. After that, try about ten old bonds, then at least ten pairs on purpose. You should see `PULL` when a pair comes. Every pair must end with one counted bond in the tray, or with `ERROR DOUBLE` and none.

## Safety

- Never plug in or unplug a motor with the power on.
- Press the stop button and unplug the machine before you reach in.
- Use a 12 V adapter of 3 A at most, marked LPS or Class 2, with the 3 A fuse fitted.

## License

[MIT](LICENSE)
