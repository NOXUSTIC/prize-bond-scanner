// Prize bond scanner, ESP32-S3-DevKitC-1 N16R8
// The phone reads each serial number and sends ADVANCE. This code moves one bond and counts it.
// Settings are in Config.h. How the machine works is in Scanner.h.
#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <Preferences.h>
#include <driver/pulse_cnt.h>
#include "Config.h"
#include "Scanner.h"

// Nordic UART service: plain text, works with free Bluetooth test apps
#define UART_SERVICE "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define UART_RX      "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"   // phone -> machine
#define UART_TX      "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"   // machine -> phone

Scanner scanner;
Preferences memory;
struct Line { char text[32]; };
QueueHandle_t jobs, outbox;
BLECharacteristic* tx = nullptr;
BLEServer* server = nullptr;
volatile bool connected = false, advertiseAgain = false;
volatile unsigned long leftAt = 0;

pcnt_unit_handle_t encoder[3];                 // the ESP32 counts the encoder edges by itself

// Counts all four edges of an encoder's A and B signals
void countEncoder(Motor m, int a, int b) {
  pcnt_unit_config_t u = {}; u.low_limit = -30000; u.high_limit = 30000; u.flags.accum_count = 1;
  ESP_ERROR_CHECK(pcnt_new_unit(&u, &encoder[m]));
  pcnt_glitch_filter_config_t f = {}; f.max_glitch_ns = 1000;
  ESP_ERROR_CHECK(pcnt_unit_set_glitch_filter(encoder[m], &f));
  for (int k = 0; k < 2; k++) {
    pcnt_chan_config_t c = {}; c.edge_gpio_num = k ? b : a; c.level_gpio_num = k ? a : b;
    pcnt_channel_handle_t h; ESP_ERROR_CHECK(pcnt_new_channel(encoder[m], &c, &h));
    pcnt_channel_set_edge_action(h, k ? PCNT_CHANNEL_EDGE_ACTION_INCREASE : PCNT_CHANNEL_EDGE_ACTION_DECREASE,
                                    k ? PCNT_CHANNEL_EDGE_ACTION_DECREASE : PCNT_CHANNEL_EDGE_ACTION_INCREASE);
    pcnt_channel_set_level_action(h, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE);
  }
  pcnt_unit_add_watch_point(encoder[m], u.low_limit); pcnt_unit_add_watch_point(encoder[m], u.high_limit);   // needed to count past the limits
  pcnt_unit_enable(encoder[m]); pcnt_unit_clear_count(encoder[m]); pcnt_unit_start(encoder[m]);
}

// ---------- the small functions Scanner.h needs ----------
namespace hal {
  unsigned long us() { return micros(); }
  void waitUntil(unsigned long t) { while ((long)(t - micros()) > 0) {} }
  void liftStep() { digitalWrite(PIN_LIFT_STEP, HIGH); delayMicroseconds(3); digitalWrite(PIN_LIFT_STEP, LOW); }
  void liftDir(bool up) { digitalWrite(PIN_LIFT_DIR, up ? LIFT_UP_LEVEL : !LIFT_UP_LEVEL); }
  void liftOn(bool on) { digitalWrite(PIN_LIFT_EN, on ? LOW : HIGH); }

  // TB6612FNG with PWMA, PWMB and STBY tied to 3.3 V. One input high: turn. Both high: brake. Both low: no current.
  static void motorPins(Motor m, int in1, int in2) {
    ledcWrite(m == FORWARD ? PIN_FWD_IN1 : PIN_REV_IN1, in1);
    ledcWrite(m == FORWARD ? PIN_FWD_IN2 : PIN_REV_IN2, in2);
  }
  void drive(Motor m, float power) {
    if (m == FORWARD ? FLIP_FORWARD_MOTOR : FLIP_REVERSE_MOTOR) power = -power;
    int off = 1023 - (int)(1023 * fabsf(power));   // turns part of the time and brakes the rest, for an even speed
    if (power >= 0) motorPins(m, 1023, off); else motorPins(m, off, 1023);
  }
  void rest(Motor m) { motorPins(m, 0, 0); }
  long counts(Motor m) {
    int n = 0; pcnt_unit_get_count(encoder[m], &n);
    return (m == FORWARD ? FLIP_FORWARD_ENCODER : FLIP_REVERSE_ENCODER) ? -n : n;
  }
  void pauseMs(int ms) { delay(ms); }
  bool topPressed() { return digitalRead(PIN_TOP_SW); }
  bool bottomPressed() { return digitalRead(PIN_BOTTOM_SW); }
  bool motorPower() { return digitalRead(PIN_STOP); }
  int sensorMv() { return analogReadMilliVolts(PIN_BOND); }
  void say(const char* text) {                 // only queued here, so a slow phone never holds up a motor
    Line l; strlcpy(l.text, text, sizeof l.text); xQueueSend(outbox, &l, 0);
  }
  void saveCal(int e, int p) { memory.putInt("empty", e); memory.putInt("paper", p); }
  void lamp(bool on) { digitalWrite(PIN_LAMP, on); }
  int lightMv() { return analogReadMilliVolts(PIN_LIGHT); }
  void saveLight(const uint16_t* oneBond, int n) { memory.putBytes("light", oneBond, n * sizeof(uint16_t)); }
}

// ---------- commands from the phone ----------
void take(String s) {
  s.trim(); s.toUpperCase();
  if (!s.length() || s.length() >= sizeof(Line)) return;
  Line l; strlcpy(l.text, s.c_str(), sizeof l.text);
  if (scanner.receive(l.text, millis()) && xQueueSend(jobs, &l, 0) != pdTRUE) scanner.busy = false;
}

class FromPhone : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) override { take(String(c->getValue().c_str())); }
};
class Link : public BLEServerCallbacks {
  void onConnect(BLEServer*) override { scanner.linkUp(); connected = true; }
  void onDisconnect(BLEServer*) override { scanner.linkDown(); connected = false; leftAt = millis(); advertiseAgain = true; }
};

void sendTask(void*) {                         // sends messages on the other processor core
  Line l;
  for (;;) {
    if (xQueueReceive(outbox, &l, pdMS_TO_TICKS(100)) == pdTRUE) {
      Serial.println(l.text);
      if (connected) { tx->setValue((uint8_t*)l.text, strlen(l.text)); tx->notify(); delay(15); }
    }
    if (advertiseAgain && millis() - leftAt > 300) { advertiseAgain = false; BLEDevice::startAdvertising(); }
  }
}

void setup() {
  // Motors off first
  digitalWrite(PIN_LIFT_EN, HIGH); pinMode(PIN_LIFT_EN, OUTPUT); digitalWrite(PIN_LIFT_EN, HIGH);
  for (int p : {PIN_LIFT_DIR, PIN_LIFT_STEP}) { pinMode(p, OUTPUT); digitalWrite(p, LOW); }
  for (int p : {PIN_FWD_IN1, PIN_FWD_IN2, PIN_REV_IN1, PIN_REV_IN2}) { ledcAttach(p, 20000, 10); ledcWrite(p, 0); }
  countEncoder(FORWARD, PIN_FWD_ENC_A, PIN_FWD_ENC_B);
  countEncoder(REVERSE, PIN_REV_ENC_A, PIN_REV_ENC_B);
  for (int p : {PIN_TOP_SW, PIN_BOTTOM_SW, PIN_STOP}) pinMode(p, INPUT);   // resistors are on the board
  pinMode(PIN_LAMP, OUTPUT); digitalWrite(PIN_LAMP, LOW);
  pinMode(PIN_LIGHT_POWER, OUTPUT); digitalWrite(PIN_LIGHT_POWER, HIGH);
  analogSetPinAttenuation(PIN_BOND, ADC_11db);
  analogSetPinAttenuation(PIN_LIGHT, ADC_11db);

  Serial.begin(115200);
  jobs = xQueueCreate(2, sizeof(Line)); outbox = xQueueCreate(24, sizeof(Line));
  memory.begin("scanner", false);
  uint16_t oneBond[Scanner::CELLS] = {};         // stays 0 until the machine has learned
  if (memory.getBytesLength("light") == sizeof oneBond) memory.getBytes("light", oneBond, sizeof oneBond);
  scanner.begin(memory.getInt("empty", 0), memory.getInt("paper", 0), oneBond);

  BLEDevice::init(BLE_NAME);
  server = BLEDevice::createServer(); server->setCallbacks(new Link());
  BLEService* s = server->createService(UART_SERVICE);
  tx = s->createCharacteristic(UART_TX, BLECharacteristic::PROPERTY_NOTIFY);
  BLECharacteristic* rx = s->createCharacteristic(UART_RX, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  rx->setCallbacks(new FromPhone());
  s->start();
  BLEDevice::getAdvertising()->addServiceUUID(UART_SERVICE);
  BLEDevice::getAdvertising()->setScanResponse(true);
  BLEDevice::startAdvertising();
  xTaskCreatePinnedToCore(sendTask, "send", 4096, nullptr, 1, nullptr, 0);
  Serial.println("Bond scanner is on. Nothing moves until the phone sends START.");
}

void loop() {
  Line l;
  if (xQueueReceive(jobs, &l, pdMS_TO_TICKS(20)) == pdTRUE) scanner.run(l.text);
  else scanner.idle();
}
