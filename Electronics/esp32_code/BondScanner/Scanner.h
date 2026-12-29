// How the machine works. It uses only the small hal:: functions, so it can also be tested on a PC.
#pragma once
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cstdint>

enum Motor { LIFT, FORWARD, REVERSE };   // REVERSE counts as positive when it pushes bonds back

namespace hal {                       // written in BondScanner.ino
  unsigned long us();                 // clock, in microseconds
  void waitUntil(unsigned long t);
  void liftStep();
  void liftDir(bool up);
  void liftOn(bool on);
  void drive(Motor m, float power);   // FORWARD or REVERSE: -1 to 1. 0 = brake
  void rest(Motor m);                 // no current
  long counts(Motor m);               // from its encoder
  void pauseMs(int ms);
  bool topPressed();
  bool bottomPressed();
  bool motorPower();                  // false while the stop button is in
  int  sensorMv();                    // low = paper
  void say(const char* text);         // to the phone and the USB port
  void saveCal(int emptyMv, int paperMv);
  void lamp(bool on);                 // infrared LED of the two-bond detector
  int  lightMv();                     // high = much light
  void saveLight(const uint16_t* oneBond, int n);
}

class Scanner {
public:
  enum State { IDLE, WORKING, READY, STOPPED };
  static constexpr int CELLS = 120;                     // room for a bond of up to 240 mm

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
  // oneBond: how much light one bond lets through, for every 2 mm of its length. All 0 = not learned yet.
  void begin(int emptyMv, int paperMv, const uint16_t* oneBond) {
    calEmpty = emptyMv; calPaper = paperMv; memcpy(one, oneBond, sizeof one);
  }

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
    else if (!strcmp(c, "LEARN"))      learn(false);
    else if (!strcmp(c, "LEARN MORE")) learn(true);
    else if (!strcmp(c, "LIGHT"))   { char t[24]; snprintf(t, sizeof t, "LIGHT %d", lightNow()); done(t); }
    else if (!strcmp(c, "UNLOAD"))  { if (power()) { state = WORKING; if (home()) finish(IDLE, "UNLOADED"); } }
    else if (!strcmp(c, "SENSOR"))  { char t[24]; snprintf(t, sizeof t, "SENSOR %d", average()); done(t); }
    else if (!strcmp(c, "CAL EMPTY")) { calEmpty = average(); calibrated(); }
    else if (!strcmp(c, "CAL PAPER")) { calPaper = average(); calibrated(); }
    else if (!strncmp(c, "JOG LIFT ", 9)) jog(LIFT, atof(c + 9));
    else if (!strncmp(c, "JOG FORWARD ", 12)) jog(FORWARD, atof(c + 12));
    else if (!strncmp(c, "JOG REVERSE ", 12)) jog(REVERSE, atof(c + 12));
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
  bool homed = false, paper = false, dropped = false;
  long liftPos = 0;                                     // steps above the bottom switch
  float made = 0;                                       // mm fed since the sensor saw the front edge
  Motor atFault = FORWARD; const char* fault = "JAM";

  // two-bond detector
  uint16_t one[CELLS] = {}, fresh[CELLS] = {};          // light through one bond: learned, and being learned.
                                                        // Piece 0 is not used for light: it holds the bond's length in 0.1 mm
  bool learning = false, lampOn = false, isDouble = false, lateDouble = false;
  int litMv = -1, darkMv = -1, cell = -1, darkAt = 0, darkCells = 0, brightCells = 0; long sum = 0; int samples = 0;
  int pulls = 0;                                        // how often the second bond was pulled back from under this one
  float ran = 0;                                        // how far the last move of the rollers really went, with the braking

  enum Result { FINISHED, HIT, STOPPED_BY_BUTTON, STOPPED_BY_PHONE, STALLED };
  static constexpr long GO = -1;                        // "keep going"

  static long lift(float mm) { return lroundf(mm * LIFT_STEPS_PER_MM); }

  // ----- messages -----
  void report(const char* word) { char t[40]; snprintf(t, sizeof t, "%s %d", word, count.load()); hal::say(t); }
  // busy ends before the message goes out, so a quick answer from the phone is not refused
  void done(const char* t) { busy = false; hal::say(t); }
  void finish(State s, const char* word) { state = s; busy = false; report(word); }
  void motorsOff() { hal::liftOn(false); hal::rest(FORWARD); hal::rest(REVERSE); hal::lamp(false); }
  void stopped() { motorsOff(); homed = false; state = STOPPED; report("STOPPED"); }
  bool fail(const char* why) {
    motorsOff(); homed = false; state = IDLE; busy = false;
    char t[48]; snprintf(t, sizeof t, "ERROR %s %d", why, count.load()); hal::say(t); return false;
  }
  bool fail(Result r) {
    if (r == STOPPED_BY_BUTTON) { stopped(); busy = false; return false; }
    if (r == STALLED) {
      char t[32]; snprintf(t, sizeof t, strcmp(fault, "JAM") ? "%s %s" : "%s", fault, atFault == FORWARD ? "FORWARD" : "REVERSE");
      return fail(t);
    }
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

  // ----- two-bond detector -----
  float bondLength() const { return one[0] ? one[0] / 10.0f : BOND_LENGTH_MM; }
  int lastCell() const { int n = (int)((bondLength() - 8) / LIGHT_CELL_MM); return n < CELLS ? n : CELLS; }
  static constexpr int FIRST_CELL = 2;                  // the first 4 mm hold the edge itself
  static constexpr int TOO_DARK = 60;                   // print that lets less light than this through tells nothing
  bool learned() const { return one[FIRST_CELL] > 0; }
  int brightest() const { int m = 0; for (int i = FIRST_CELL; i < lastCell(); i++) if (one[i] > m) m = one[i]; return m; }

  int lightNow() {                                      // LED on minus LED off, so room light does not count
    long s = 0;
    for (int i = 0; i < 8; i++) { hal::lamp(true); hal::pauseMs(1); s += hal::lightMv(); hal::lamp(false); hal::pauseMs(1); s -= hal::lightMv(); }
    return s / 8;
  }
  void lookStart() { lateDouble = false; brightCells = pulls = 0; memset(fresh, 0, sizeof fresh); lookAgain(); }
  void lookAgain() {
    isDouble = false; darkCells = 0; cell = -1; sum = 0; samples = 0; litMv = darkMv = -1;
    lampOn = true; hal::lamp(true);
  }
  // Reads the light once and switches the LED over. True when it has been read with and without the LED.
  bool blink() {
    int v = hal::lightMv(); (lampOn ? litMv : darkMv) = v;
    lampOn = !lampOn; hal::lamp(lampOn);
    return litMv >= 0 && darkMv >= 0;
  }
  // Called every millisecond while a bond passes.
  void look(float mm) {
    if (!blink()) return;
    int c = (int)(mm / LIGHT_CELL_MM);
    if (c != cell) { if (samples) judge(cell, sum / samples); cell = c; sum = 0; samples = 0; }
    sum += litMv - darkMv; samples++;
  }
  // The least and the most light one bond lets through at piece c. Bonds slip a little, so the pieces around it count too:
  void throughOne(int c, int& low, int& high) const {
    low = 100000; high = 0;
    int near = 1 + c / 20;                              // 2 mm either side at the front, 8 mm at the back
    for (int i = c - near; i <= c + near; i++) if (i >= FIRST_CELL && i < lastCell()) { if (one[i] < low) low = one[i]; if (one[i] > high) high = one[i]; }
  }
  void judge(int c, long light) {
    if (c < FIRST_CELL || c >= (learning ? CELLS : lastCell())) return;
    if (light < 0) light = 0;
    fresh[c] = light < 1 ? 1 : light;
    if (learning) return;
    int low, high; throughOne(c, low, high);
    if (low >= TOO_DARK) {
      darkCells = light < low * DOUBLE_LIGHT ? darkCells + 1 : 0;
      if (darkCells == 1 && !isDouble) darkAt = c;
      if (darkCells * LIGHT_CELL_MM >= DOUBLE_MM) isDouble = true;
    }

    if (light > high * 1.7f + 100) brightCells++;
  }

  // Did the bond move all the way? Then the light went up and down like the learned print.
  // If it was stuck and the rollers slipped on it, the light stayed the same.
  bool cameOut() const {
    float end = 0.85f;                                  // where the next bond lies over this one the print looks different
    if (lateDouble) end = fminf(end, (darkAt - 1) * LIGHT_CELL_MM / bondLength());
    float half = (0.4f + end) / 2;
    return likeLearned(0.4f, half) && likeLearned(half, end);
  }
  bool likeLearned(float from, float to) const {
    int a = bondLength() * from / LIGHT_CELL_MM, b = bondLength() * to / LIGHT_CELL_MM; float best = 0;
    for (int slip = -4; slip <= 4; slip++) {            // the bond may have slipped a few mm
      float n = 0, x = 0, y = 0, xx = 0, yy = 0, xy = 0;
      for (int i = a; i < b; i++) {
        int j = i + slip; if (j < FIRST_CELL || j >= lastCell() || !fresh[i]) continue;
        float p = fresh[i], q = one[j]; n++; x += p; y += q; xx += p * p; yy += q * q; xy += p * q;
      }
      if (n < 8) continue;
      float u = n * xx - x * x, v = n * yy - y * y;
      if (u > 0 && v > 0) { float same = (n * xy - x * y) / sqrtf(u * v); if (same > best) best = same; }   // 1 = the same pattern
    }
    return best > 0.7f;
  }

  // Feeds one single bond and remembers how much light it lets through
  void learn(bool more) {
    if (state != IDLE && state != READY) return done("ERROR NOT_READY");
    if (!calOk()) return done("ERROR CALIBRATE");
    if (more && !learned()) return done("ERROR LEARN");
    if (!power()) return;
    paper = false; if (seesPaper()) { fail("CLEAR_PATH"); return; }
    state = WORKING; hal::say("LIFTING");
    if (!homed && !home()) return;
    int up = raise();
    if (up < 0) return;
    if (up == 0) return endBatch("EMPTY");
    learning = true; bool ok = moveBond(); learning = false;
    if (!ok) return;
    if (fresh[0] < 800 || fresh[0] > CELLS * LIGHT_CELL_MM * 10) { fail("LENGTH"); return; }
    if (more && abs((int)fresh[0] - (int)one[0]) > 40) { fail("LENGTH"); return; }     // 4 mm different: not a clean feed
    int cells = lastCell(); if (!more) { uint16_t old = one[0]; one[0] = fresh[0]; cells = lastCell(); one[0] = old; }
    long total = 0; int n = 0, lo = 100000, hi = 0;
    for (int i = FIRST_CELL; i < cells; i++) {
      int v = fresh[i]; if (!v) { fail("LEARN"); return; }              // a piece was missed
      if (more && one[i] && one[i] < v) v = fresh[i] = one[i];                    // keep the darkest bond seen
      total += v; n++; if (v < lo) lo = v; if (v > hi) hi = v;
    }
    int mean = total / n;
    if (mean < 300)  { fail("TOO_DARK"); return; }                      // turn the screw of RV1
    if (mean > 2400) { fail("TOO_BRIGHT"); return; }
    memcpy(one, fresh, sizeof one); hal::saveLight(one, CELLS);
    if (!home()) return;
    state = IDLE; char t[56]; snprintf(t, sizeof t, "LEARNED %d %d %d %d", lo, mean, hi, fresh[0] / 10); done(t);
  }

  // ----- one move of the lift -----
  // onStep(steps done) returns GO, or how many more steps to make (0 = stop here).
  template <class F> Result move(bool up, long steps, float speed, bool stopIfPhoneGone, F onStep) {
    hal::liftDir(up); hal::liftOn(true); hal::pauseMs(2);
    unsigned long next = hal::us(); bool wasHit = false;
    for (long n = 0; n < steps; ) {
      if (!hal::motorPower()) return STOPPED_BY_BUTTON;
      if (stopNow || (stopIfPhoneGone && !allowed)) return STOPPED_BY_PHONE;
      hal::liftStep(); n++; liftPos += up ? 1 : -1;
      long more = onStep(n);
      if (more != GO) { wasHit = true; if (more <= 0) break; if (n + more < steps) steps = n + more; }
      float near = n < steps - n ? n : steps - n;
      float v = sqrtf(LIFT_START * LIFT_START + 2 * LIFT_ACCEL * near);
      next += (unsigned long)(1e6f / (v < speed ? v : speed));
      unsigned long now = hal::us(); if ((long)(now - next) > 0) next = now;   // never rush to catch up
      hal::waitUntil(next);
    }
    return wasHit ? HIT : FINISHED;
  }

  // ----- one move of the two N20 motors -----
  // Each motor follows a point that moves at the wanted speed. If it falls far behind, something is stuck.
  struct Follow {
    Motor m; float perMm, top, aim = 0, v = 0; long start;
    Follow(Motor motor) : m(motor), perMm(motor == FORWARD ? FWD_COUNTS_PER_MM : REV_COUNTS_PER_MM),
      top(motor == FORWARD ? FWD_TOP_SPEED : REV_TOP_SPEED), start(hal::counts(motor)) {}
    float at() const { return (hal::counts(m) - start) / perMm; }
    // Returns null, or what is wrong
    const char* tick(float want, float dt) {
      float dv = FEED_ACCEL * dt; v += want > v + dv ? dv : want < v - dv ? -dv : want - v;
      aim += v * dt;
      float is = at(), behind = aim - is;
      if (fabsf(behind) > 12) return fabsf(is) < 1 ? "MOTOR" : (is > 0) != (aim > 0) ? "ENCODER" : "JAM";
      float p = v / top + behind * 0.15f;
      hal::drive(m, p > 1 ? 1 : p < -1 ? -1 : p); return nullptr;
    }
  };
  // Turns both motors until "master" has made mm. Speeds in mm/s. Less than 0 = the other way.
  // onTick(mm done) is called every millisecond. It returns GO, or how many more mm to make (0 = stop here).
  template <class F> Result turn(Motor master, float mm, float forward, float reverse, bool stopIfPhoneGone, F onTick) {
    Follow f(FORWARD), r(REVERSE); Result result = FINISHED; const float dt = 0.001f;
    unsigned long next = hal::us();
    for (;;) {
      if (!hal::motorPower()) { result = STOPPED_BY_BUTTON; break; }
      if (stopNow || (stopIfPhoneGone && !allowed)) { result = STOPPED_BY_PHONE; break; }
      float is = fabsf(master == FORWARD ? f.at() : r.at()), left = mm - is;
      if (left <= 0) break;
      float more = onTick(is);
      if (more != GO) { result = HIT; if (more <= 0) break; if (more < left) { mm = is + more; left = more; } }
      float slow = sqrtf(2 * FEED_ACCEL * left) + 6, full = fabsf(master == FORWARD ? forward : reverse);
      float share = slow < full ? slow / full : 1;
      fault = f.tick(forward * share, dt); atFault = FORWARD;
      if (!fault) { fault = r.tick(reverse * share, dt); atFault = REVERSE; }
      if (fault) { result = STALLED; break; }
      next += 1000; unsigned long now = hal::us(); if ((long)(now - next) > 0) next = now;
      hal::waitUntil(next);
    }
    if (result >= STOPPED_BY_BUTTON) { hal::rest(FORWARD); hal::rest(REVERSE); }
    else { hal::drive(FORWARD, 0); hal::drive(REVERSE, 0); hal::pauseMs(30); }       // brake
    ran = fabsf(master == FORWARD ? f.at() : r.at());
    return result;
  }
  template <class S> static bool sure(S pressed) { return pressed() && pressed() && pressed(); }

  // ----- lift -----
  // Goes down slowly until the bottom switch clicks.
  bool home() {
    bool topAtStart = hal::topPressed(), wrongWay = false;
    if (!sure(hal::bottomPressed)) {
      long limit = homed ? liftPos + lift(5) : lift(LIFT_MAX_MM + 7);
      Result r = move(false, limit, LIFT_SLOW, true, [&](long) -> long {
        if (sure(hal::bottomPressed)) return 0;
        if (!topAtStart && sure(hal::topPressed)) { wrongWay = true; return 0; }
        return GO;
      });
      if (r == STOPPED_BY_BUTTON || r == STOPPED_BY_PHONE) return fail(r);
      if (wrongWay) return fail("LIFT_DIRECTION");
      if (r != HIT) return fail("BOTTOM_SWITCH");
    }
    liftPos = 0; homed = true; hal::liftOn(false); return true;
  }

  // Raises the pile until the top bond pushes the pickup arm up and the top switch clicks.
  // Returns 1 when ready, 0 when the pile is empty, -1 when it failed.
  int raise() {
    bool quickStart = dropped; dropped = false;
    if (!sure(hal::topPressed)) {
      if (quickStart) {                                 // most of the way back, a little faster
        Result r = move(true, lift(DROP_MM - 0.6f), LIFT_FAST, true, [&](long) -> long { return sure(hal::topPressed) ? 0 : GO; });
        if (r >= STOPPED_BY_BUTTON) { fail(r); return -1; }
      }
      bool stuck = false; long room = lift(LIFT_MAX_MM) - liftPos;
      if (!sure(hal::topPressed) && room > 0) {
        Result r = move(true, room, LIFT_SLOW, true, [&](long) -> long {
          if (sure(hal::topPressed)) return 0;
          if (liftPos > lift(4) && hal::bottomPressed() && sure(hal::bottomPressed)) { stuck = true; return 0; }
          return GO;
        });
        if (r >= STOPPED_BY_BUTTON) { fail(r); return -1; }
        if (stuck) { fail("BOTTOM_SWITCH"); return -1; }
      }
    }
    hal::pauseMs(60); hal::liftOn(false);         // the screw holds the plate by itself
    return sure(hal::topPressed) ? 1 : 0;
  }

  void endBatch(const char* word) {                     // plate back down, ready for the next pile
    if (home()) finish(IDLE, word);
  }

  // ----- START or NEW: find the bottom, then lift the pile up to the rollers -----
  void job(bool fresh) {
    if (!calOk()) return done("ERROR CALIBRATE");
    if (!learned()) return done("ERROR LEARN");
    if (state == READY && !fresh) return finish(READY, "READY");
    if (!power()) return;
    paper = false; seesPaper();
    if (seesPaper()) { fail("CLEAR_PATH"); return; }    // a bond is still between the rollers
    if (fresh) count = 0;
    if (count >= BATCH_LIMIT) return done("ERROR SEND_NEW");
    state = WORKING; hal::say("LIFTING");
    if (!homed && !home()) return;
    int r = raise();
    if (r < 0) return;
    if (r == 0) return endBatch("EMPTY");
    if (liftPos < lift(DROP_MM)) { if (home()) { state = IDLE; done("ERROR TOO_MANY"); } return; }   // no room to let go of the pile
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
    if (!moveBond()) return;

    // Lift the pile again, so the phone can read the next bond
    if (count >= BATCH_LIMIT) return endBatch("DONE");
    int up = raise();
    if (up < 0) return;
    if (up == 0) return endBatch("EMPTY");
    next();
  }

  enum Feed { OUT, ONE, TWO, FAILED };                  // the bond is out, only one is left, two are there, or the phone has been told why not

  // Moves one bond out. If two come together and pulling the second one back does not help, it puts both back and tries again, slower.
  bool moveBond() {
    for (int tries = 0; ; tries++) {
      Feed f = feedOne(tries ? RETRY_SPEED : FEED_SPEED);
      if (f != TWO) return f == OUT;
      if (!letGo() || !putBack(made + NIP_TO_EYE_MM + 12)) return false;
      if (tries >= RETRIES) return fail("DOUBLE");      // both are back on the pile
      char t[16]; snprintf(t, sizeof t, "RETRY %d", tries + 1); hal::say(t);
      int up = raise();
      if (up < 0) return false;
      if (up == 0) return fail("DOUBLE");
    }
  }

  // Drops the lift, so the pickup roller lets go of the pile. With "pull" the lower roller turns back as soon as it has let go.
  bool letGo(bool pull = false) {
    if (dropped) return true;
    Result r = move(false, lift(DROP_MM), LIFT_FAST, false, [&](long n) -> long {
      if (pull && n == lift(DROP_MM * 0.6f)) hal::drive(REVERSE, REVERSE_SPEED / REV_TOP_SPEED + 0.15f);
      return sure(hal::bottomPressed) ? 0 : GO;
    });
    if (r >= STOPPED_BY_BUTTON) return fail(r);
    hal::liftOn(false); if (pull) hal::drive(REVERSE, 0);
    if (r == HIT) { liftPos = 0; return fail("TOO_MANY"); }
    if (sure(hal::topPressed)) return fail("TOP_SWITCH");                // it should have let go
    dropped = true; return true;
  }

  bool pathClear() { paper = true; bool p = true; for (int i = 0; i < 5; i++) { p = seesPaper(); hal::pauseMs(1); } return !p; }

  // Both rollers run backwards. A bond that is out of the rollers is no longer moved, so "too far" does no harm.
  bool putBack(float mm, const char* ifBlocked = "CLEAR_PATH") {
    Result r = turn(FORWARD, mm, -FEED_SPEED, FEED_SPEED, false, [](float) -> float { return GO; });
    hal::lamp(false);
    if (r >= STOPPED_BY_BUTTON) return fail(r);
    return pathClear() ? true : fail(ifBlocked);
  }

  // Two bonds are between the rollers. The forward roller holds the first one still, and the lower roller pulls the second one back.
  // Once the second one is out from between them, the lower roller presses on the first one and stands still. But its O-rings still touch
  // the front of the second bond and would take it along again. So then both rollers turn back a little, until it is free.
  // Returns ONE when the light shows a single bond again.
  Feed pullBack() {
    int c = (int)(made / LIGHT_CELL_MM), low, high; throughOne(c, low, high);
    if (pulls++ >= PULLS || low < TOO_DARK) return TWO;
    hal::say("PULL");
    int both = lightNow(), bright = 0;
    if (!letGo(true)) return FAILED;
    lookAgain();
    const float on = NIP_TO_EYE_MM * 3;                                              // enough, even if the second bond moves much slower than the roller
    Result r = turn(REVERSE, PULL_MM + on, 0, REVERSE_SPEED, false, [&](float mm) -> float {
      if (!blink()) return GO;
      int light = litMv - darkMv; bool there = seesPaper();                          // the first bond must still be there
      bright = there && light > low * DOUBLE_LIGHT && light > both * 1.3f ? bright + 1 : 0;
      return bright >= 40 ? on : mm < PULL_MM ? GO : 0;                              // one is left: on, until the second one is out from between the rollers
    });
    if (r >= STOPPED_BY_BUTTON) { fail(r); return FAILED; }
    if (bright < 40) return TWO;
    r = turn(FORWARD, FREE_MM, -FEED_SPEED, FEED_SPEED, false, [](float) -> float { return GO; });
    if (r >= STOPPED_BY_BUTTON) { fail(r); return FAILED; }
    made -= ran; lookAgain(); return ONE;
  }

  Feed feedOne(float speed) {
    auto no = [&](const char* why) { fail(why); return FAILED; };
    // 1. Feed until the sensor sees the front edge, then a little more. The two rollers hold the bond by then.
    if (!pathClear()) return no("CLEAR_PATH");
    if (!learning && lightNow() < brightest() * 0.7f) return no("LIGHT");   // LED, detector or a wire
    made = 0; lookStart();
    int seen = 0; float foundAt = -1;
    Result r = turn(FORWARD, SEEK_MM, speed, REVERSE_SPEED, false, [&](float mm) -> float {
      if (foundAt >= 0) { made = mm - foundAt; look(made); return isDouble ? 0 : GO; }
      seen = seesPaper() ? seen + 1 : 0;
      if (seen < 3) return GO;
      foundAt = mm; return LEAD_MM;
    });
    if (r >= STOPPED_BY_BUTTON) { fail(r); return FAILED; }
    if (r == FINISHED) {
      // An empty plate also clicks the top switch, but only at the very top
      if (liftPos >= lift(EMPTY_MM)) { motorsOff(); endBatch("EMPTY"); return FAILED; }
      return no("NO_BOND");
    }
    if (isDouble) { made = ran - foundAt; Feed left = pullBack(); if (left != ONE) return left; }

    // 2. Drop the lift, so only the rollers move this bond and the next one is left alone.
    if (!letGo()) return FAILED;

    // 3. Feed until the sensor sees the gap behind the bond, and a little more, so the rings push it out.
    //    The next bond may follow with no gap. Then stop where this bond must have left the rollers.
    const float len = bondLength(), late = len - 24;
    const float end = learning ? CELLS * LIGHT_CELL_MM : len * 1.06f + TAIL_MM;
    float gapAt = -1, before = made; bool gap = false;
    auto watch = [&](float mm) -> float {
      made = before + mm;
      if (gap) return GO;
      look(made);
      if (brightCells >= 15) return 0;
      if (isDouble && !lateDouble) { if (pulls || made < late) return 0; lateDouble = true; }   // the next bond's front lies over this one's back
      if (seesPaper()) { gapAt = -1; return GO; }
      if (gapAt < 0) gapAt = made;
      if (made < len * (learning ? 0.5f : 0.93f) || made - gapAt < GAP_CHECK_MM) return GO;
      gap = true; return TAIL_MM;
    };
    for (;;) {
      r = turn(FORWARD, end - before + (pulls ? 20 : 0), speed, REVERSE_SPEED, false, watch);     // a pull may have moved this bond back a little
      hal::lamp(false);
      if (r >= STOPPED_BY_BUTTON) { fail(r); return FAILED; }
      if (brightCells >= 15) return no("LIGHT");        // far too much light: RV1 was turned, or the bond is not in the light
      if (!isDouble || lateDouble) break;
      made = before + ran; Feed left = pullBack(); if (left != ONE) return left;
      before = made;
    }
    if (gap && made - gapAt < TAIL_MM) {                // the gap came late: still push the bond all the way out
      r = turn(FORWARD, TAIL_MM - (made - gapAt), speed, REVERSE_SPEED, false, [](float) -> float { return GO; });
      if (r >= STOPPED_BY_BUTTON) { fail(r); return FAILED; }
    }
    if (gap && lateDouble) return no("CHECK_TRAY");     // both backs came together, so both are out: a person must look
    if (learning) { if (!gap) return no("JAM"); fresh[0] = lroundf(gapAt * 10); }
    else if (gap) { count++; report("COUNT"); }

    // 4. Put the next bond back behind the rollers, if it was dragged along.
    if (!putBack(gap ? BACK_MM : BACK_LATE_MM, gap ? "CLEAR_PATH" : "CHECK_TRAY")) return FAILED;
    if (!gap) {                                         // no gap, and now the path is clear. Did this bond really go out?
      if (pulls || !cameOut()) return no("CHECK_TRAY"); // after a pull there must be a gap
      count++; report("COUNT");
    }
    return OUT;
  }

  // ----- small test moves, for setting up -----
  void jog(Motor m, float mm) {
    if (state != IDLE && state != READY) return done("ERROR NOT_READY");
    if (!power()) return;
    if (!(fabsf(mm) <= (m == LIFT ? 20 : 200)) || mm == 0) return done("ERROR TOO_FAR");
    bool up = mm > 0; state = WORKING; Result r;
    if (m == LIFT) r = move(up, lift(fabsf(mm)), LIFT_SLOW, true, [&](long) -> long {
      return (up ? sure(hal::topPressed) : sure(hal::bottomPressed)) ? 0 : GO;
    });
    else {
      float v = up ? RETRY_SPEED : -RETRY_SPEED;
      r = turn(m, fabsf(mm), m == FORWARD ? v : 0, m == REVERSE ? v : 0, true, [](float) -> float { return GO; });
    }
    if (r >= STOPPED_BY_BUTTON) { fail(r); return; }
    motorsOff(); homed = false; finish(IDLE, "JOGGED");
  }
};
