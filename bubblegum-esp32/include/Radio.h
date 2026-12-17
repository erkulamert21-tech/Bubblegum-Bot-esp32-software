#pragma once
#include <stdint.h>
#include "Protocol.h"

// Receives ControlPackets from the controller over ESP-NOW.
namespace radio {
bool begin();                       // init WiFi + ESP-NOW; prints this board's MAC
bool latest(ControlPacket &out);    // newest valid packet; false if none yet
uint32_t msSinceLastPacket();
void inject(const uint8_t *data, int len);  // feed a packet from another source (WebSocket)
}
