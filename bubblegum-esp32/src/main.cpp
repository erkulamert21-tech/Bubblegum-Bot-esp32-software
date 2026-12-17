// Bubblegum robot main firmware (ESP32-S3)
//
// Controls (default mapping, change in handleControls()):
//   Left stick   : drive (Y = forward/back, X = turn)
//   Right stick  : mode 0 -> X = arm base,   Y = shoulder
//                  mode 1 -> X = wrist roll, Y = elbow
//   SELECT       : toggle right-stick mode
//   X / Y        : wrist pitch up / down
//   A / B        : gripper close / open
//   L3 / R3      : aux servo - / + (stick clicks)
//   L bumper     : slow mode (hold)
//   R bumper     : arm to home pose
//   START        : arm / disarm the robot (boots DISARMED)
//   E-STOP       : always disarms (browser: Esc key / big red button)
//
// Packets come from EITHER the ESP-NOW handheld OR the browser page; both
// use the same ControlPacket. Use one at a time.
//
// Safety: if no valid packet arrives for FAILSAFE_TIMEOUT_MS the drivetrain
// stops immediately and the arm holds its pose.

#include <Arduino.h>
#include "Config.h"
#include "Protocol.h"
#include "Drivetrain.h"
#include "Arm.h"
#include "Radio.h"
#include "WebLink.h"

static Drivetrain drive;
static Arm arm;
static bool armed = false;
static uint8_t stickMode = 0;
static uint16_t prevButtons = 0;
static bool failsafe = true;

static float axis(int16_t raw) {
  int v = constrain((int)raw, -1000, 1000);
  if (abs(v) < STICK_DEADZONE) return 0.0f;
  // rescale so output starts at 0 just outside the deadzone
  float f = (abs(v) - STICK_DEADZONE) / float(1000 - STICK_DEADZONE);
  f = f * f * (v > 0 ? 1 : -1);   // squared curve: finer control near center
  return f;
}

static void setLed(uint8_t r, uint8_t g, uint8_t b) {
#if STATUS_LED_PIN >= 0
  neopixelWrite(STATUS_LED_PIN, r, g, b);
#endif
}

static void handleControls(const ControlPacket &p) {
  uint16_t pressed = p.buttons & ~prevButtons;   // rising edges
  prevButtons = p.buttons;

  if (p.buttons & BTN_ESTOP) {
    if (armed) Serial.println("E-STOP");
    armed = false;
    drive.emergencyStop();
    arm.stopAll();
    return;
  }

  if (pressed & BTN_START) {
    armed = !armed;
    Serial.printf("Robot %s\n", armed ? "ARMED" : "DISARMED");
    if (!armed) { drive.emergencyStop(); arm.stopAll(); }
  }
  if (pressed & BTN_SELECT) {
    stickMode ^= 1;
    Serial.printf("Right stick mode %d\n", stickMode);
  }
  if (!armed) return;

  // Drivetrain
  float scale = (p.buttons & BTN_L_BUMPER) ? SLOW_MODE_SCALE : 1.0f;
  drive.arcade(axis(p.ly), axis(p.lx), scale);

  // Arm
  if (pressed & BTN_R_BUMPER) { arm.goHome(); return; }
  float rx = axis(p.rx), ry = axis(p.ry);
  if (stickMode == 0) {
    arm.setVelocity(SV_BASE, rx);
    arm.setVelocity(SV_SHOULDER, ry);
    arm.setVelocity(SV_WRIST_ROLL, 0);
    arm.setVelocity(SV_ELBOW, 0);
  } else {
    arm.setVelocity(SV_WRIST_ROLL, rx);
    arm.setVelocity(SV_ELBOW, ry);
    arm.setVelocity(SV_BASE, 0);
    arm.setVelocity(SV_SHOULDER, 0);
  }
  float grip = 0;
  if (p.buttons & BTN_A) grip -= 1;   // close
  if (p.buttons & BTN_B) grip += 1;   // open
  arm.setVelocity(SV_GRIPPER, grip);
  auto pair = [&](uint16_t plus, uint16_t minus) {
    return float(((p.buttons & plus) ? 1 : 0) - ((p.buttons & minus) ? 1 : 0));
  };
  arm.setVelocity(SV_WRIST_PITCH, pair(BTN_X, BTN_Y));
  arm.setVelocity(SV_AUX, pair(BTN_R_STICK, BTN_L_STICK));
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\nBubblegum firmware starting");
  drive.begin();
  if (!arm.begin()) Serial.println("PCA9685 not found on I2C! Check SDA/SCL/VCC wiring.");
  if (!radio::begin()) Serial.println("ESP-NOW init FAILED");
  weblink::begin();
  Serial.println("Boot complete. Press START on the controller to arm.");
}

void loop() {
  static uint32_t lastTick = 0, lastPrint = 0, lastTelem = 0;
  weblink::loop();                   // service the browser as often as possible
  uint32_t now = millis();
  if (now - lastTick < 10) return;   // 100 Hz control loop
  lastTick = now;

  ControlPacket p;
  bool lost = radio::msSinceLastPacket() > FAILSAFE_TIMEOUT_MS;
  if (lost) {
    if (!failsafe) Serial.println("FAILSAFE: controller signal lost");
    failsafe = true;
    drive.emergencyStop();
    arm.stopAll();
    prevButtons = 0;
  } else if (radio::latest(p)) {
    if (failsafe) Serial.println("Controller link OK");
    failsafe = false;
    handleControls(p);
  }

  drive.update();
  arm.update();

  if (failsafe)      setLed(20, 0, 0);    // red: no signal
  else if (!armed)   setLed(20, 12, 0);   // amber: connected, disarmed
  else               setLed(0, 20, 0);    // green: armed

  if (now - lastTelem >= TELEMETRY_MS) {
    lastTelem = now;
    char buf[200];
    int n = snprintf(buf, sizeof(buf), "{\"armed\":%d,\"fs\":%d,\"mode\":%d,\"L\":%.2f,\"R\":%.2f,\"arm\":[",
                     armed, failsafe, stickMode, drive.left(), drive.right());
    for (int i = 0; i < NUM_SERVOS && n < (int)sizeof(buf) - 8; i++)
      n += snprintf(buf + n, sizeof(buf) - n, i ? ",%.0f" : "%.0f", arm.angle(i));
    snprintf(buf + n, sizeof(buf) - n, "]}");
    weblink::sendStatus(buf);
  }

  if (now - lastPrint > 500) {
    lastPrint = now;
    Serial.printf("armed=%d fs=%d L=%.2f R=%.2f arm=[", armed, failsafe, drive.left(), drive.right());
    for (int i = 0; i < NUM_SERVOS; i++) Serial.printf(i ? " %.0f" : "%.0f", arm.angle(i));
    Serial.println("]");
  }
}
