#include "Radio.h"
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include "Config.h"

namespace {
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
ControlPacket lastPkt;
volatile bool havePkt = false;
volatile uint32_t lastRxMs = 0;

void handle(const uint8_t *data, int len) {
  if (len != sizeof(ControlPacket)) return;
  ControlPacket p;
  memcpy(&p, data, sizeof(p));
  if (p.magic != PROTOCOL_MAGIC || p.version != PROTOCOL_VERSION) return;
  if (p.checksum != packetChecksum(p)) return;
  portENTER_CRITICAL(&mux);
  lastPkt = p;
  havePkt = true;
  lastRxMs = millis();
  portEXIT_CRITICAL(&mux);
}

#if ESP_ARDUINO_VERSION_MAJOR >= 3
void onRecv(const esp_now_recv_info_t *, const uint8_t *data, int len) { handle(data, len); }
#else
void onRecv(const uint8_t *, const uint8_t *data, int len) { handle(data, len); }
#endif
}  // namespace

namespace radio {
bool begin() {
  // AP+STA: the soft-AP is the browser's hotspot, and ESP-NOW rides on the
  // same radio/channel, so both controllers work.
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_SSID, AP_PASSWORD, WIFI_CHANNEL);
  esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE);
  Serial.printf("WiFi hotspot \"%s\" up, browser controller at http://%s\n",
                AP_SSID, WiFi.softAPIP().toString().c_str());
  Serial.print("Robot MAC (put this in the controller): ");
  Serial.println(WiFi.macAddress());   // STA MAC: what ESP-NOW peers target
  if (esp_now_init() != ESP_OK) return false;
  esp_now_register_recv_cb(onRecv);
  return true;
}

void inject(const uint8_t *data, int len) { handle(data, len); }

bool latest(ControlPacket &out) {
  portENTER_CRITICAL(&mux);
  bool ok = havePkt;
  if (ok) out = lastPkt;
  portEXIT_CRITICAL(&mux);
  return ok;
}

uint32_t msSinceLastPacket() {
  if (!havePkt) return UINT32_MAX;
  return millis() - lastRxMs;
}
}  // namespace radio
