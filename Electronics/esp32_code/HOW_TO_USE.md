# ESP32 code: how to load and use it

## 1. Load it
1. Unplug the 12 V adapter.
2. Open `BondScanner/BondScanner.ino` in Arduino IDE. It needs the "esp32" boards package by Espressif (tested with 3.3.10). No other library is needed.
3. In `Config.h`, change `PHONE_PIN`. Set `BOND_LENGTH_MM` to your real bond.
4. Tools menu:
   - Board: **ESP32S3 Dev Module**
   - Flash Size: **16MB**
   - PSRAM: **OPI PSRAM**
   - Partition Scheme: **16M Flash (3MB APP/9.9MB FATFS)**
   - USB CDC On Boot: **Disabled**
5. Connect the USB port marked UART and press Upload. Unplug USB before you plug the 12 V in again.

## 2. Talk to it from the iPhone
Until there is an app, use a free Bluetooth test app such as "nRF Connect" or "LightBlue".
1. Connect to **BondScanner**.
2. Turn on notifications for the characteristic that starts with `6E400003`. The machine's messages come here.
3. Write text to the one that starts with `6E400002`. Send `PIN 482915` first (use your own PIN).

## 3. First set-up. No bonds, no hands inside
Keep the stop button in reach. Set both driver currents first, as the wiring diagram says.
1. `JOG LIFT 2`. The plate must go UP. If it goes down, change `LIFT_UP_LEVEL` to `LOW`.
2. `JOG FEED 20`. The rollers must push towards the tray. If not, change `FEED_OUT_LEVEL` to `LOW`.
3. Press the stop button. You must see `STOPPED`. Release it. Nothing may move.
4. `CAL EMPTY` with nothing over the bond sensor.
5. Unplug the 12 V. Lay a bond over the sensor, plug in, connect, send the PIN, then `CAL PAPER`. It must end with `OK`. It is saved.
6. Take the bond out. Load about ten old bonds. Send `NEW`, then `ADVANCE` once for each bond.

## 4. Commands
| Send | What it does |
|---|---|
| `PIN 482915` | Unlocks the machine. Needed after every connection |
| `NEW` | Count back to 0, find the bottom, lift the pile to the rollers |
| `ADVANCE` | Move one bond to the tray and count it |
| `PAUSE` | Finish this bond, then wait |
| `START` | Go on after a pause, stop or error. Keeps the count |
| `STOP` | Halt at once. The red button is still the real emergency stop |
| `UNLOAD` | Plate down |
| `STATUS` | State and count |
| `SENSOR` | Bond sensor reading in millivolts |
| `CAL EMPTY`, `CAL PAPER` | Teach the bond sensor |
| `JOG LIFT 5`, `JOG LIFT -5`, `JOG FEED 50` | Small test moves in mm |

## 5. Messages
| Message | Meaning |
|---|---|
| `READY 12` | 12 counted. The phone may read the next bond, then send `ADVANCE` |
| `COUNT 13` | A bond has left |
| `DONE 500` / `EMPTY 480` | Batch limit reached / pile finished. The plate goes down |
| `PAUSED`, `HALTED`, `STOPPED` | Waiting / stopped by the phone / stop button is in |
| `RELEASED` | Stop button is out again. Send `START` |
| `BUSY`, `LOCKED` | Still working / send the PIN first |
| `ERROR NO_BOND` | Nothing reached the sensor. Check the pile and rollers |
| `ERROR JAM` | Too long: a jam, or two bonds stuck together |
| `ERROR CLEAR_PATH` | A bond is still over the sensor. Take it out |
| `ERROR BOTTOM_SWITCH`, `ERROR TOP_SWITCH` | Switch or its wire has a fault |
| `ERROR LIFT_DIRECTION` | The lift went up when it should go down |
| `ERROR CALIBRATE` | Do `CAL EMPTY` and `CAL PAPER` |

After a stop, jam or `CLEAR_PATH`, the bond you take out by hand is **not** in the count. Press the stop button and unplug before you reach in.

## 6. Rule for the iPhone app
Read the serial only after `READY`. Save it. Send one `ADVANCE`. If `COUNT` does not go up by one, show an error, and do not save that bond as done.
