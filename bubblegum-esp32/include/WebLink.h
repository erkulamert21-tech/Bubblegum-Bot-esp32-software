#pragma once
// Browser controller: serves the controller page over HTTP (port 80) and
// receives ControlPackets as binary WebSocket messages (port WS_PORT).
namespace weblink {
void begin();
void loop();                           // call every loop iteration
void sendStatus(const char *json);     // broadcast telemetry to all browsers
int clients();
}
