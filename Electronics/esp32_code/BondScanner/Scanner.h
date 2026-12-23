// How the machine works. It uses only the small hal:: functions, so it can also be tested on a PC.
#pragma once
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>

enum Motor { LIFT, FEED };

namespace hal {                       // written in BondScanner.ino
  unsigned long us();                 // clock, in microseconds
  void waitUntil(unsigned long t);
  void step(Motor m);
  void setDir(Motor m, bool forward); // forward = lift up, or bond out
  void enable(Motor m, bool on);
  void pauseMs(int ms);
  bool topPressed();
  bool bottomPressed();
  bool motorPower();                  // false while the stop button is in
  int  sensorMv();                    // low = paper
  void say(const char* text);         // to the phone and the USB port
  void saveCal(int emptyMv, int paperMv);
}

class Scanner {
public:
  enum State { IDLE, WORKING, READY, STOPPED };

  // ----- called when the phone connects, leaves or sends something. May run on another task. -----
  void linkUp()   { allowed = false; wrongPins = 0; }
  void linkDown() { allowed = false; }

  // Returns true if the command must be put in the queue for run().
  bool receive(const char* c, unsigned long nowMs) {
    if (!strncmp(c, "PIN ", 4)) { checkPin(c + 4, nowMs); return false; }
    if (!allowed) { hal::say("LOCKED"); return false; }
    if (!strcmp(c, "STOP"))   { stopNow = true; return false; }
    if (!strcmp(c, "PAUSE"))  { pauseSoon = true; if (!busy) { State r = READY; state.compare_exchange_strong(r, IDLE); report("PAUSED"); } return false; }
    if (!strcmp(c, "STATUS")) { status(); return false; }
    if (busy.exchange(true)) { hal::say("BUSY"); return false; }   // one job at a time
    stopNow = pauseSoon = false;
    return true;
  }

  // ----- called from loop() -----
  void begin(int emptyMv, int paperMv) { calEmpty = emptyMv; calPaper = paperMv; }

  void idle() {                                         // while no command waits
    if (busy) return;
    if (!hal::motorPower()) { if (state != STOPPED) stopped(); }
    else if (state == STOPPED) { state = IDLE; hal::say("RELEASED"); }   // still waits for START
    if (state == READY && !allowed) state = IDLE;       // phone has gone
  }

  void run(const char* c) {
    if (!allowed) { busy = false; return; }             // phone left before the job began
    if (!strcmp(c, "START"))        job(false);
    else if (!strcmp(c, "NEW"))     job(true);
    else if (!strcmp(c, "ADVANCE")) advance();
    else if (!strcmp(c, "UNLOAD"))  { if (power()) { state = WORKING; if (home()) finish(IDLE, "UNLOADED"); } }
    else if (!strcmp(c, "SENSOR"))  { char t[24]; snprintf(t, sizeof t, "SENSOR %d", average()); done(t); }
    else if (!strcmp(c, "CAL EMPTY")) { calEmpty = average(); calibrated(); }
    else if (!strcmp(c, "CAL PAPER")) { calPaper = average(); calibrated(); }
    else if (!strncmp(c, "JOG LIFT ", 9)) jog(LIFT, atof(c + 9));
    else if (!strncmp(c, "JOG FEED ", 9)) jog(FEED, atof(c + 9));
    else done("UNKNOWN");
    // each job clears "busy" itself, just before its last message
  }

  std::atomic<State> state{IDLE};
  std::atomic<int> count{0};
  std::atomic<bool> busy{false}, allowed{false};

private:
  std::atomic<bool> stopNow{false}, pauseSoon{false};
  int wrongPins = 0; unsigned long lockedAt = 0;
  int calEmpty = 0, calPaper = 0;
  bool homed = false, mayBeCovered = false, paper = false;
  long liftPos = 0;                                     // steps above the bottom switch

  enum Result { FINISHED, HIT, STOPPED_BY_BUTTON, STOPPED_BY_PHONE };
  static constexpr long GO = -1;                        // "keep going"

  static long lift(float mm) { return lroundf(mm * LIFT_STEPS_PER_MM); }
  static long feed(float mm) { return lroundf(mm * FEED_STEPS_PER_MM); }
  static long exitR(float mm) { return lroundf(mm * EXIT_STEPS_PER_MM); }

  // ----- messages -----
  void report(const char* word) { char t[40]; snprintf(t, sizeof t, "%s %d", word, count.load()); hal::say(t); }
  // busy ends before the message goes out, so a quick answer from the phone is not refused
  void done(const char* t) { busy = false; hal::say(t); }
  void finish(State s, const char* word) { state = s; busy = false; report(word); }
  void motorsOff() { hal::enable(LIFT, false); hal::enable(FEED, false); }
  void stopped() { motorsOff(); homed = false; state = STOPPED; report("STOPPED"); }
  bool fail(const char* why) {
    motorsOff(); homed = false; state = IDLE; busy = false;
    char t[48]; snprintf(t, sizeof t, "ERROR %s %d", why, count.load()); hal::say(t); return false;
  }
  bool fail(Result r) {
    if (r == STOPPED_BY_BUTTON) { stopped(); busy = false; return false; }
    motorsOff(); homed = false; finish(IDLE, "HALTED"); return false;
  }
  bool power() { if (hal::motorPower()) return true; stopped(); busy = false; return false; }
  void status() {
    static const char* names[] = {"IDLE", "WORKING", "READY", "STOPPED"};
    char t[48]; snprintf(t, sizeof t, "STATUS %s %d", names[state.load()], count.load()); hal::say(t);
  }
  void checkPin(const char* p, unsigned long now) {
    if (wrongPins >= 3 && now - lockedAt < 30000) { hal::say("WAIT 30"); return; }
    if (!strcmp(p, PHONE_PIN)) { wrongPins = 0; allowed = true; hal::say("HELLO"); status(); return; }
    wrongPins++; lockedAt = now; hal::say("WRONG PIN");
  }

  // ----- bond sensor -----
  int average() { long s = 0; for (int i = 0; i < 32; i++) { s += hal::sensorMv(); hal::pauseMs(1); } return s / 32; }
  bool calOk() const { return calEmpty - calPaper >= 300; }
  void calibrated() {
    if (calOk()) hal::saveCal(calEmpty, calPaper);
    char t[48]; snprintf(t, sizeof t, "CAL %d %d %s", calEmpty, calPaper, calOk() ? "OK" : "NOT YET"); done(t);
  }
  bool seesPaper() {                                    // two levels, so it does not flicker
    int v = hal::sensorMv(), span = calEmpty - calPaper;
    paper = v < calPaper + span * (paper ? 0.6f : 0.4f);
    return paper;
  }

  // ----- one move of one motor -----
  // onStep(steps done) returns GO, or how many more steps to make (0 = stop here).
  template <class F> Result move(Motor m, bool forward, long steps, float speed, bool stopIfPhoneGone, F onStep) {
    hal::setDir(m, forward); hal::enable(m, true); hal::pauseMs(2);
    unsigned long next = hal::us(); bool wasHit = false;
    for (long n = 0; n < steps; ) {
      if (!hal::motorPower()) return STOPPED_BY_BUTTON;
      if (stopNow || (stopIfPhoneGone && !allowed)) return STOPPED_BY_PHONE;
      hal::step(m); n++;
      if (m == LIFT) liftPos += forward ? 1 : -1;
      long more = onStep(n);
      if (more != GO) { wasHit = true; if (more <= 0) break; if (n + more < steps) steps = n + more; }
      float near = n < steps - n ? n : steps - n;
      float v = sqrtf(START_SPEED * START_SPEED + 2 * ACCEL * near);
      next += (unsigned long)(1e6f / (v < speed ? v : speed));
      unsigned long now = hal::us(); if ((long)(now - next) > 0) next = now;   // never rush to catch up
      hal::waitUntil(next);
    }
    return wasHit ? HIT : FINISHED;
  }
  template <class S> static bool sure(S pressed) { return pressed() && pressed() && pressed(); }

  // ----- lift -----
  // Goes down slowly until the bottom switch clicks.
  bool home() {
    bool topAtStart = hal::topPressed(), wrongWay = false;
    if (!sure(hal::bottomPressed)) {
      long limit = homed ? liftPos + lift(5) : lift(LIFT_MAX_MM + 7);
      Result r = move(LIFT, false, limit, LIFT_SLOW, true, [&](long) -> long {
        if (sure(hal::bottomPressed)) return 0;
        if (!topAtStart && sure(hal::topPressed)) { wrongWay = true; return 0; }
        return GO;
      });
      if (r == STOPPED_BY_BUTTON || r == STOPPED_BY_PHONE) return fail(r);
      if (wrongWay) return fail("LIFT_DIRECTION");
      if (r != HIT) return fail("BOTTOM_SWITCH");
    }
    liftPos = 0; homed = true; hal::enable(LIFT, false); return true;
  }

  // Raises the pile until the top bond pushes the pickup arm up and the top switch clicks.
  // Returns 1 when ready, 0 when the pile is empty, -1 when it failed.
  int raise(bool quickStart) {
    if (!sure(hal::topPressed)) {
      if (quickStart) {                                 // most of the way back, a little faster
        Result r = move(LIFT, true, lift(DROP_MM - 0.6f), LIFT_FAST, true, [&](long) -> long { return sure(hal::topPressed) ? 0 : GO; });
        if (r >= STOPPED_BY_BUTTON) { fail(r); return -1; }
      }
      bool stuck = false; long room = lift(LIFT_MAX_MM) - liftPos;
      if (!sure(hal::topPressed) && room > 0) {
        Result r = move(LIFT, true, room, LIFT_SLOW, true, [&](long) -> long {
          if (sure(hal::topPressed)) return 0;
          if (liftPos > lift(4) && hal::bottomPressed() && sure(hal::bottomPressed)) { stuck = true; return 0; }
          return GO;
        });
        if (r >= STOPPED_BY_BUTTON) { fail(r); return -1; }
        if (stuck) { fail("BOTTOM_SWITCH"); return -1; }
      }
    }
    hal::pauseMs(60); hal::enable(LIFT, false);         // the screw holds the plate by itself
    return sure(hal::topPressed) ? 1 : 0;
  }

  void endBatch(const char* word) {                     // plate back down, ready for the next pile
    if (home()) finish(IDLE, word);
  }

  // ----- START or NEW: find the bottom, then lift the pile up to the rollers -----
  void job(bool fresh) {
    if (!calOk()) return done("ERROR CALIBRATE");
    if (state == READY && !fresh) return finish(READY, "READY");
    if (!power()) return;
    paper = false; seesPaper();
    if (!homed) mayBeCovered = false;
    if (seesPaper() && !mayBeCovered) { fail("CLEAR_PATH"); return; }    // a bond is still between the rollers
    if (fresh) count = 0;
    if (count >= BATCH_LIMIT) return done("ERROR SEND_NEW");
    state = WORKING; hal::say("LIFTING");
    if (!homed && !home()) return;
    int r = raise(false);
    if (r < 0) return;
    if (r == 0) return endBatch("EMPTY");
    next();
  }

  void next() {                                         // after each bond
    if (count >= BATCH_LIMIT) return endBatch("DONE");
    if (pauseSoon || !allowed) return finish(IDLE, "PAUSED");
    finish(READY, "READY");
  }

  // ----- ADVANCE: move one bond out and count it -----
  void advance() {
    if (state != READY) return done("ERROR NOT_READY");
    if (!power()) return;
    state = WORKING;

    // 1. Feed until the sensor sees the front edge, then a little more, into the exit rollers
    paper = false; seesPaper(); bool covered = seesPaper();
    if (covered && !mayBeCovered) { fail("CLEAR_PATH"); return; }
    Result r;
    if (covered) r = move(FEED, true, feed(LEAD_MM), FEED_SPEED, false, [](long) -> long { return GO; });
    else {
      int seen = 0; bool found = false;
      r = move(FEED, true, feed(SEEK_MM), FEED_SPEED, false, [&](long n) -> long {
        if (found || n % 8) return GO;
        seen = seesPaper() ? seen + 1 : 0;
        if (seen < 3) return GO;
        found = true; return feed(LEAD_MM);
      });
      if (r == FINISHED) {
        // An empty plate also clicks the top switch, but only at the very top
        if (liftPos >= lift(EMPTY_MM)) { hal::enable(FEED, false); return endBatch("EMPTY"); }
        fail("NO_BOND"); return;
      }
    }
    if (r >= STOPPED_BY_BUTTON) { fail(r); return; }

    // 2. Drop the lift, so the pickup roller lets go of the next bond.
    //    Near the bottom there is less room, so the first bonds of a full pile get a smaller drop.
    bool dropped = false;
    if (liftPos > 0 && !sure(hal::bottomPressed)) {
      long drop = lift(DROP_MM); dropped = liftPos >= drop; if (!dropped) drop = liftPos;
      r = move(LIFT, false, drop, LIFT_FAST, false, [](long) -> long { return sure(hal::bottomPressed) ? 0 : GO; });
      if (r >= STOPPED_BY_BUTTON) { fail(r); return; }
      if (r == HIT) { liftPos = 0; dropped = false; }
      hal::enable(LIFT, false);
      if (dropped && sure(hal::topPressed)) { fail("TOP_SWITCH"); return; }   // it should have let go
    }
    mayBeCovered = !dropped;

    // 3. Pull the bond out until the sensor sees the gap behind it. Count it there.
    // 4. Run on a little, so the bond leaves the exit rollers.
    long shortest = exitR(BOND_LENGTH_MM * 0.8f - LEAD_MM), longest = exitR(BOND_LENGTH_MM * 1.35f - LEAD_MM);
    long gapAt = -1; bool counted = false;
    r = move(FEED, true, longest + exitR(TAIL_MM), FEED_SPEED, false, [&](long n) -> long {
      if (counted || n % 8) return GO;
      if (seesPaper()) { gapAt = -1; return n > longest ? 0 : GO; }
      if (gapAt < 0) gapAt = n;
      if (n < shortest || n - gapAt < exitR(GAP_CHECK_MM)) return GO;
      counted = true; count++; report("COUNT");
      long left = exitR(TAIL_MM) - (n - gapAt); return left > 1 ? left : 1;
    });
    hal::enable(FEED, false);
    if (r >= STOPPED_BY_BUTTON) { fail(r); return; }
    if (!counted) { fail("JAM"); return; }              // too long: a jam, or two bonds end to end

    // 5. Lift the pile again, so the phone can read the next bond
    if (count >= BATCH_LIMIT) return endBatch("DONE");
    int up = raise(dropped);
    if (up < 0) return;
    if (up == 0) return endBatch("EMPTY");
    next();
  }

  // ----- small test moves, for setting up -----
  void jog(Motor m, float mm) {
    if (state != IDLE && state != READY) return done("ERROR NOT_READY");
    if (!power()) return;
    float most = m == LIFT ? 20 : 200;
    if (!(fabsf(mm) <= most) || mm == 0) return done("ERROR TOO_FAR");
    if (m == FEED && mm < 0) return done("ERROR TOO_FAR");   // never pull a bond backwards
    bool up = mm > 0; state = WORKING;
    Result r = move(m, up, m == LIFT ? lift(fabsf(mm)) : exitR(mm), m == LIFT ? LIFT_SLOW : FEED_SPEED, true, [&](long) -> long {
      return m == LIFT && (up ? sure(hal::topPressed) : sure(hal::bottomPressed)) ? 0 : GO;
    });
    if (r >= STOPPED_BY_BUTTON) { fail(r); return; }
    motorsOff(); homed = false; finish(IDLE, "JOGGED");
  }
};
