# ESP32 code: how to load and use it

This code is for circuit board **v3** (three rollers, two N20 motors with encoders). It does not work on board v1 or v2.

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
Keep the stop button in reach. Set the lift driver's current first, as the wiring diagram says.
1. `JOG LIFT 2`. The plate must go UP. If it goes down, change `LIFT_UP_LEVEL` to `LOW`.
2. `JOG FORWARD 50`. The upper roller must push towards the tray. If it turns the other way, set `FLIP_FORWARD_MOTOR` to `true`. If you see `ERROR ENCODER FORWARD`, set `FLIP_FORWARD_ENCODER` to `true`.
   Then `JOG REVERSE 50`. The lower roller must push **back**, towards the pile. Its settings are `FLIP_REVERSE_MOTOR` and `FLIP_REVERSE_ENCODER`.
3. Press the stop button. You must see `STOPPED`. Release it. Nothing may move.
4. `CAL EMPTY` with nothing over the bond sensor.
5. Unplug the 12 V. Lay a bond over the sensor, plug in, connect, send the PIN, then `CAL PAPER`. It must end with `OK`. It is saved.
6. Leave the bond there and send `LIGHT`. Turn the small screw of RV1 with a plastic screwdriver until it shows about 1500. It takes many turns. Do not touch the other parts: the board has 12 V on it.
7. Unplug, take the bond out, plug in and connect again. Load **one** single bond and send `LEARN`. It must end with `LEARNED`. The bond goes to the tray and is not counted.
8. Load one very dirty bond and send `LEARN MORE`. Do this with a few different bonds, always one at a time.
9. Load about ten old bonds. Send `NEW`, then `ADVANCE` once for each bond. Compare the count with the bonds in the tray.
10. Try at least ten pairs on purpose: lay two bonds exactly on top of each other, and also a little shifted. You should see `PULL`: the upper roller stops and holds the first bond, and the lower roller pulls the second one back. Look from the side: before the first bond goes on, the lower roller must no longer touch the second one. If pulling is not enough, you see `RETRY 1` and so on, while both bonds go back. In the end either **one** bond is in the tray and counted, or you see `ERROR DOUBLE` and nothing is counted. **Do not use the machine for real bonds until this works every time.**
11. Look at the bonds you used for this. If pulling marks them, set `PULLS` to `0` in `Config.h`: the machine then puts both back at once. If putting them back creases them, set `RETRIES` to `0`: the machine then stops at the first double that pulling can't separate.

If a pair gets past, raise `DOUBLE_LIGHT` in `Config.h` a little (0.8 at most). If single bonds give `PULL`, `RETRY` or `ERROR DOUBLE`, send `LEARN MORE` with one of them, or lower it. After any change, try the pairs again. Do `LEARN` again if you turn RV1.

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
| `LEARN` | Feed one single bond and remember how much light it lets through. Not counted |
| `LEARN MORE` | The same with another bond. Keeps the darkest one |
| `LIGHT` | Two-bond detector reading in millivolts |
| `JOG LIFT 5`, `JOG LIFT -5` | Move the plate, in mm |
| `JOG FORWARD 50`, `JOG REVERSE 50` | Turn one roller, in mm. A minus sign turns it the other way |

## 5. Messages
| Message | Meaning |
|---|---|
| `READY 12` | 12 counted. The phone may read the next bond, then send `ADVANCE` |
| `COUNT 13` | A bond has left |
| `PULL` | Two bonds came. The upper roller holds the first one, and the lower roller pulls the second one back until it no longer touches it |
| `RETRY 1` | They are still together. Both went back, and it tries again slower. Up to 3 times |
| `DONE 500` / `EMPTY 480` | Batch limit reached / pile finished. The plate goes down |
| `PAUSED`, `HALTED`, `STOPPED` | Waiting / stopped by the phone / stop button is in |
| `RELEASED` | Stop button is out again. Send `START` |
| `BUSY`, `LOCKED` | Still working / send the PIN first |
| `ERROR NO_BOND` | Nothing reached the sensor. Check the pile and rollers |
| `ERROR DOUBLE` | Two bonds still together after 3 more tries. **Neither is counted.** Both are back on the pile. Take them off and separate them by hand |
| `ERROR CHECK_TRAY` | The machine can't tell whether the last bond came out. It is **not** counted. Look in the tray and compare serials. If it often comes after `PULL`, the upper roller slips: clean its O-rings |
| `ERROR LIGHT` | Two-bond detector: dirt, a loose wire, a dead LED, or RV1 was turned |
| `ERROR LEARN` | Do `LEARN` with one single bond |
| `ERROR TOO_DARK`, `ERROR TOO_BRIGHT` | Turn RV1, check with `LIGHT`, then `LEARN` again |
| `ERROR JAM` | A roller is blocked, or a bond is stuck |
| `ERROR MOTOR FORWARD` / `REVERSE` | That motor does not turn, or its encoder is not connected |
| `ERROR ENCODER FORWARD` / `REVERSE` | Its encoder counts the wrong way. See section 3 |
| `ERROR LENGTH` | `LEARN` measured a length that can't be right. Try again with one clean bond |
| `ERROR TOO_MANY` | The pile is too high. Take some bonds off |
| `ERROR CLEAR_PATH` | A bond is still over the bond sensor. Take it out |
| `ERROR BOTTOM_SWITCH`, `ERROR TOP_SWITCH` | Switch or its wire has a fault |
| `ERROR LIFT_DIRECTION` | The lift went up when it should go down |
| `ERROR CALIBRATE` | Do `CAL EMPTY` and `CAL PAPER` |

After a stop, jam or `CLEAR_PATH`, the bond you take out by hand is **not** in the count. Press the stop button and unplug before you reach in.

## 6. Rule for the iPhone app
Read the serial only after `READY`. Save it. Send one `ADVANCE`. If `COUNT` does not go up by one, show an error, and do not save that bond as done. `PULL` and `RETRY` need no answer. After `ERROR DOUBLE`, both bonds go back on the pile and are read again. After `ERROR CHECK_TRAY`, ask the person to compare the last serial with the tray. Also check that every serial is new.

## 7. How it feeds one bond
1. The forward roller turns out and the lower roller turns back, until the bond is 14 mm past the sensor.
2. The lift drops 5 mm, so the pickup roller lets go of the pile.
3. The bond goes on until the sensor sees the gap behind it. It is counted there, and the rubber rings push it out.
4. Both rollers run back 80 mm, in case the next bond was dragged along.
5. The lift comes up again and the phone may read.

If the light shows two bonds, the forward (upper) roller stops and holds the first one still. The lift drops, so the pickup roller lets go, and the lower roller pulls the second bond back (`PULL`). When the light shows one bond again, the lower roller turns 39 mm more, until the second bond is out from between the two rollers. Its front edge still lies on the lower roller's O-rings then, so both rollers turn back 10 mm (`FREE_MM`). Now the lower roller no longer touches the second bond, and the first bond goes on and is counted.

If that does not work in about 2 seconds, nothing is counted, and both rollers run back until the front edges are behind the rollers (`RETRY`). Then it tries again at half speed. In the simulation, pulling takes about 1 to 2 seconds more than a single bond, and a `RETRY` about 9 seconds more.

With 1 second of reading time per bond, a batch of 500 takes about 80 minutes in the simulation. This code was tested only in a simulated machine, never with real bonds.
