#include "WebLink.h"
#include <Arduino.h>
#include <WebServer.h>
#include <WebSocketsServer.h>   // library: "WebSockets" by Markus Sattler (links2004)
#include "Config.h"
#include "Radio.h"
#include "ControllerPage.h"     // generated from web/controller.html by tools/make_page.py

namespace {
WebServer http(80);
WebSocketsServer ws(WS_PORT);
int nClients = 0;

void onWsEvent(uint8_t num, WStype_t type, uint8_t *payload, size_t len) {
  switch (type) {
    case WStype_CONNECTED:    nClients++; Serial.printf("Browser #%u connected\n", num); break;
    case WStype_DISCONNECTED: if (nClients > 0) nClients--; Serial.printf("Browser #%u left\n", num); break;
    case WStype_BIN:          radio::inject(payload, (int)len); break;   // same checks as ESP-NOW
    default: break;
  }
}
}  // namespace

namespace weblink {
void begin() {
  http.on("/", []() { http.send_P(200, "text/html", CONTROLLER_HTML); });
  http.begin();
  ws.begin();
  ws.onEvent(onWsEvent);
}
void loop() { http.handleClient(); ws.loop(); }
void sendStatus(const char *json) { if (nClients > 0) ws.broadcastTXT(json); }
int clients() { return nClients; }
}  // namespace weblink
