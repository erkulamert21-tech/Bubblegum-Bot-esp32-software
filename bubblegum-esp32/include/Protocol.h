#pragma once
#include <stdint.h>
#include <stddef.h>

// Packet the controller sends to the robot. Keep this file IDENTICAL on
// both the controller and the robot.
// Joysticks are centered at 0, range -1000..1000 (already deadzone-free is NOT
// assumed; the robot applies its own deadzone).

static const uint8_t PROTOCOL_MAGIC   = 0xB6;   // "Bubblegum"
static const uint8_t PROTOCOL_VERSION = 1;

// Button bit positions in ControlPacket::buttons
enum Button : uint16_t {
  BTN_A        = 1 << 0,   // gripper close
  BTN_B        = 1 << 1,   // gripper open
  BTN_X        = 1 << 2,   // wrist pitch up
  BTN_Y        = 1 << 3,   // wrist pitch down
  BTN_L_BUMPER = 1 << 4,   // slow / precision mode (hold)
  BTN_R_BUMPER = 1 << 5,   // arm home pose
  BTN_START    = 1 << 6,   // arm/disarm (toggle)
  BTN_SELECT   = 1 << 7,   // right stick mode: base/shoulder <-> wrist/elbow
  BTN_L_STICK  = 1 << 8,   // aux servo -
  BTN_R_STICK  = 1 << 9,   // aux servo +
  BTN_ESTOP    = 1 << 10,  // emergency stop: always DISARMS (never toggles)
};

#pragma pack(push, 1)
struct ControlPacket {
  uint8_t  magic;      // PROTOCOL_MAGIC
  uint8_t  version;    // PROTOCOL_VERSION
  uint16_t seq;        // increments every packet
  int16_t  lx, ly;     // left stick
  int16_t  rx, ry;     // right stick
  uint16_t buttons;    // Button bitmask
  uint8_t  checksum;   // XOR of all previous bytes
};
#pragma pack(pop)

inline uint8_t packetChecksum(const ControlPacket &p) {
  const uint8_t *b = reinterpret_cast<const uint8_t *>(&p);
  uint8_t c = 0;
  for (size_t i = 0; i < sizeof(ControlPacket) - 1; i++) c ^= b[i];
  return c;
}
