// Example custom controller: 2 analog joysticks + buttons -> ESP-NOW -> robot.
// Only needed if your controller is ESP32-based. Pins are placeholders.
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include "Protocol.h"

// Paste the "Robot MAC" printed by the robot at boot:
static uint8_t ROBOT_MAC[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};  // broadcast until set
static const int WIFI_CHANNEL = 1;

static const int PIN_LX = 1, PIN_LY = 2, PIN_RX = 4, PIN_RY = 5;   // ADC1 pins
static const bool INVERT_LY = true, INVERT_RY = true;              // most sticks read up = low
struct Btn { int pin; uint16_t bit; };
static const Btn BUTTONS[] = {
  {6, BTN_A}, {7, BTN_B}, {8, BTN_X}, {9, BTN_Y},
  {10, BTN_L_BUMPER}, {11, BTN_R_BUMPER}, {12, BTN_START}, {13, BTN_SELECT},
};
static int center[4];

static int16_t readAxis(int pin, int c, bool inv) {
  int raw = analogRead(pin);                       // 0..4095
  long v = raw >= c ? map(raw, c, 4095, 0, 1000) : map(raw, 0, c, -1000, 0);
  v = constrain(v, -1000, 1000);
  return inv ? -v : v;
}

void setup() {
  Serial.begin(115200);
  for (auto &b : BUTTONS) pinMode(b.pin, INPUT_PULLUP);   // buttons to GND
  const int pins[4] = {PIN_LX, PIN_LY, PIN_RX, PIN_RY};
  for (int i = 0; i < 4; i++) center[i] = analogRead(pins[i]);  // calibrate at rest

  WiFi.mode(WIFI_STA);
  esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE);
  if (esp_now_init() != ESP_OK) Serial.println("ESP-NOW init failed");
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, ROBOT_MAC, 6);
  peer.channel = WIFI_CHANNEL;
  peer.encrypt = false;
  esp_now_add_peer(&peer);
}

void loop() {
  static uint16_t seq = 0;
  ControlPacket p{};
  p.magic = PROTOCOL_MAGIC;
  p.version = PROTOCOL_VERSION;
  p.seq = seq++;
  p.lx = readAxis(PIN_LX, center[0], false);
  p.ly = readAxis(PIN_LY, center[1], INVERT_LY);
  p.rx = readAxis(PIN_RX, center[2], false);
  p.ry = readAxis(PIN_RY, center[3], INVERT_RY);
  for (auto &b : BUTTONS) if (digitalRead(b.pin) == LOW) p.buttons |= b.bit;
  p.checksum = packetChecksum(p);
  esp_now_send(ROBOT_MAC, (uint8_t *)&p, sizeof(p));
  delay(20);   // 50 Hz
}
