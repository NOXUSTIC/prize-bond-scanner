// Settings for the prize bond scanner. Change numbers here, not in the other files.
#pragma once

// ---------- CHANGE THIS before you use the machine ----------
#define PHONE_PIN "482915"          // the phone must send this before the machine obeys it
#define BLE_NAME  "BondScanner"

// ---------- Your bond (measure a real one) ----------
const float BOND_LENGTH_MM = 160;   // the long side
const int   BATCH_LIMIT    = 500;   // stops here

// ---------- Pins, fixed by the circuit board ----------
const int PIN_LIFT_DIR = 4, PIN_LIFT_STEP = 5, PIN_LIFT_EN = 6;
const int PIN_FEED_DIR = 7, PIN_FEED_STEP = 15, PIN_FEED_EN = 16;
const int PIN_TOP_SW = 17, PIN_BOTTOM_SW = 18;   // LOW = not pressed. HIGH = pressed, or a broken wire
const int PIN_STOP = 8;                          // HIGH = motors have power
const int PIN_BOND = 9;                          // low voltage = paper

// ---------- Motor directions ----------
// If a motor turns the wrong way, change its value from HIGH to LOW.
const int LIFT_UP_LEVEL = HIGH;
const int FEED_OUT_LEVEL = HIGH;

// ---------- Machine sizes (1/16 step, 3200 steps per turn) ----------
const float LIFT_STEPS_PER_MM = 1600;    // screw moves 2 mm per turn
const float FEED_STEPS_PER_MM = 84.9;    // paper moved by the pickup and feed rollers (24 mm, half speed)
const float EXIT_STEPS_PER_MM = 50.9;    // paper moved by the exit rollers (20 mm)
const float LIFT_MAX_MM  = 81;           // highest the plate may go above the bottom switch
const float EMPTY_MM     = 78;           // no bond found with the plate above this: the pile is finished
const float DROP_MM      = 3;            // how far the lift drops so the pickup lets go
const float LEAD_MM      = 10;           // feed this much after the sensor sees the front edge
const float TAIL_MM      = 12;           // run this much after the back edge
const float SEEK_MM      = 80;           // give up if no bond has reached the sensor by now
const float GAP_CHECK_MM = 2.5;          // a gap must last this long, so dark print is not taken for one

// ---------- Speeds, in steps per second ----------
const float LIFT_FAST = 4800;            // 3 mm/s
const float LIFT_SLOW = 2400;            // 1.5 mm/s, used when looking for a switch
const float FEED_SPEED = 4000;           // lower this if bonds slip or tear
const float START_SPEED = 500;
const float ACCEL = 16000;               // steps per second, each second
