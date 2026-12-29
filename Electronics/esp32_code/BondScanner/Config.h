// Settings for the prize bond scanner. Change numbers here, not in the other files.
#pragma once

// ---------- CHANGE THIS before you use the machine ----------
#define PHONE_PIN "482915"          // the phone must send this before the machine obeys it
#define BLE_NAME  "BondScanner"

// ---------- Your bond (measure a real one) ----------
const float BOND_LENGTH_MM = 160;   // the long side. LEARN measures it exactly
const int   BATCH_LIMIT    = 500;   // stops here

// ---------- Pins, fixed by circuit board v3 ----------
const int PIN_LIFT_DIR = 4, PIN_LIFT_STEP = 5, PIN_LIFT_EN = 6;
const int PIN_FWD_ENC_A = 7, PIN_FWD_ENC_B = 15;      // encoder of the forward motor
const int PIN_FWD_IN1 = 17, PIN_FWD_IN2 = 16;         // forward motor
const int PIN_REV_IN1 = 18, PIN_REV_IN2 = 8;          // reverse motor
const int PIN_REV_ENC_A = 10, PIN_REV_ENC_B = 11;     // encoder of the reverse motor
const int PIN_TOP_SW = 12, PIN_BOTTOM_SW = 13;        // LOW = not pressed. HIGH = pressed, or a broken wire
const int PIN_STOP = 14;                              // HIGH = motors have power
const int PIN_BOND = 9;                               // low voltage = paper
const int PIN_LIGHT = 1;                              // two-bond detector. High voltage = much light
const int PIN_LAMP = 2;                               // its infrared LED
const int PIN_LIGHT_POWER = 42;                       // feeds the detector

// ---------- Motor directions ----------
const int LIFT_UP_LEVEL = HIGH;          // lift goes the wrong way: change to LOW
const bool FLIP_FORWARD_MOTOR = false;   // JOG FORWARD 50 must push paper out. If not: true
const bool FLIP_REVERSE_MOTOR = false;   // JOG REVERSE 50 must push paper back. If not: true
const bool FLIP_FORWARD_ENCODER = false; // after "ERROR ENCODER FORWARD": true
const bool FLIP_REVERSE_ENCODER = false; // after "ERROR ENCODER REVERSE": true

// ---------- Machine sizes ----------
const float LIFT_STEPS_PER_MM = 1600;    // 1/16 step, 3200 per turn. The screw moves 2 mm per turn
const float ENCODER_COUNTS = 4200;       // per turn of the N20 output shaft: 7 pulses x 4 edges x 150 gear
const float FWD_COUNTS_PER_MM = ENCODER_COUNTS * 2 / (3.1416f * 24);   // belt 2:1, roller 24 mm
const float REV_COUNTS_PER_MM = ENCODER_COUNTS / (3.1416f * 24);       // straight on the roller shaft
const float FWD_TOP_SPEED = 125;         // mm/s of the roller at full power (200 turns a minute at 12 V)
const float REV_TOP_SPEED = 250;
const float LIFT_MAX_MM  = 88;           // highest the plate may go above the bottom switch
const float EMPTY_MM     = 80;           // no bond found with the plate above this: the pile is finished
const float DROP_MM      = 5;            // how far the lift drops so the pickup roller lets go
const float NIP_TO_EYE_MM = 13;          // from the two rollers to the bond sensor
const float LEAD_MM      = 14;           // feed this much after the sensor sees the front edge, then drop the lift
const float TAIL_MM      = 11;           // run this much after the back edge, so the rings push the bond out
const float SEEK_MM      = 85;           // give up if no bond has reached the sensor by now
const float GAP_CHECK_MM = 0.8;          // a gap must last this long
const float BACK_MM      = 80;           // after each bond both rollers run back this far, to put a dragged bond back

const float BACK_LATE_MM = 105;          // the same, when the next bond followed with no gap

// ---------- Finding two bonds at once ----------
// An infrared LED shines through the bond. Two bonds let much less light through than one.
const float DOUBLE_LIGHT = 0.72;         // two bonds, if less than this share of one bond's light comes through.
                                         // Raise it (to 0.8 at most) if doubles get past. Lower it if single bonds are stopped.
const float DOUBLE_MM    = 6;            // for at least this long
const float LIGHT_CELL_MM = 2;           // the light is compared in pieces this long
const int   PULLS        = 2;            // two bonds: hold the first one still and pull the second one back, this many times. 0 = never
const float PULL_MM      = 80;           // how far the lower roller turns back for that, once the pickup roller has let go
const float FREE_MM      = 10;           // then both rollers turn back this far, so that the lower roller no longer touches the second bond.
                                         // Not more, or the first bond comes out of the rollers too
const int   RETRIES      = 3;            // if that does not help: put both back and try again this many times, then stop

// ---------- Speeds ----------
const float LIFT_FAST = 4800;            // steps per second. 3 mm/s
const float LIFT_SLOW = 2400;            // 1.5 mm/s, used when looking for a switch
const float LIFT_START = 500;
const float LIFT_ACCEL = 16000;          // steps per second, each second
const float FEED_SPEED  = 80;            // mm/s. Lower this if bonds slip or tear
const float RETRY_SPEED = 40;            // slower, so the reverse roller has more time to hold the second bond
const float REVERSE_SPEED = 50;          // reverse roller while a bond goes out
const float FEED_ACCEL  = 500;           // mm/s, each second
