// Prize bond scanner, ESP32-S3-DevKitC-1 N16R8
// The phone reads each serial number and sends ADVANCE. This code moves one bond and counts it.
// Settings are in Config.h. How the machine works is in Scanner.h.
#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <Preferences.h>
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

// ---------- the small functions Scanner.h needs ----------
namespace hal {
  unsigned long us() { return micros(); }
  void waitUntil(unsigned long t) { while ((long)(t - micros()) > 0) {} }
  void step(Motor m) {
    int p = m == LIFT ? PIN_LIFT_STEP : PIN_FEED_STEP;
    digitalWrite(p, HIGH); delayMicroseconds(3); digitalWrite(p, LOW);
  }
  void setDir(Motor m, bool forward) {
    int level = m == LIFT ? LIFT_UP_LEVEL : FEED_OUT_LEVEL;
    digitalWrite(m == LIFT ? PIN_LIFT_DIR : PIN_FEED_DIR, forward ? level : !level);
  }
  void enable(Motor m, bool on) { digitalWrite(m == LIFT ? PIN_LIFT_EN : PIN_FEED_EN, on ? LOW : HIGH); }
  void pauseMs(int ms) { delay(ms); }
  bool topPressed() { return digitalRead(PIN_TOP_SW); }
  bool bottomPressed() { return digitalRead(PIN_BOTTOM_SW); }
  bool motorPower() { return digitalRead(PIN_STOP); }
  int sensorMv() { return analogReadMilliVolts(PIN_BOND); }
  void say(const char* text) {                 // only queued here, so a slow phone never holds up a motor
    Line l; strlcpy(l.text, text, sizeof l.text); xQueueSend(outbox, &l, 0);
  }
  void saveCal(int e, int p) { memory.putInt("empty", e); memory.putInt("paper", p); }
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
  for (int p : {PIN_LIFT_EN, PIN_FEED_EN}) { digitalWrite(p, HIGH); pinMode(p, OUTPUT); digitalWrite(p, HIGH); }
  for (int p : {PIN_LIFT_DIR, PIN_LIFT_STEP, PIN_FEED_DIR, PIN_FEED_STEP}) { pinMode(p, OUTPUT); digitalWrite(p, LOW); }
  for (int p : {PIN_TOP_SW, PIN_BOTTOM_SW, PIN_STOP}) pinMode(p, INPUT);   // resistors are on the board
  analogSetPinAttenuation(PIN_BOND, ADC_11db);

  Serial.begin(115200);
  jobs = xQueueCreate(2, sizeof(Line)); outbox = xQueueCreate(24, sizeof(Line));
  memory.begin("scanner", false);
  scanner.begin(memory.getInt("empty", 0), memory.getInt("paper", 0));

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
