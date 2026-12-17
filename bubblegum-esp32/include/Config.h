#pragma once
// ======================================================================
//  Bubblegum hardware config. ALL pins, limits and mappings live here.
//
//  Parts: ESP32-S3-WROOM, 4x 12 V 550 RPM gear motors on 2x DROK L298N
//  dual H-bridges, 7 servos on a PCA9685 16-ch board (I2C).
//
//  Pin notes for ESP32-S3-WROOM: avoid strapping pins 0, 3, 45, 46,
//  USB pins 19/20, UART0 43/44, flash/PSRAM pins 26-37.
//  Every pin below is a placeholder: change it to match your wiring.
// ======================================================================
#include <stdint.h>

// ---------- Drivetrain: 4 motors, skid-steer (tank) ------------------
// Each L298N channel: EN (PWM, remove the 5V jumper on ENA/ENB!) + IN1/IN2.
// L298N #1 -> left side  (A = front-left,  B = rear-left)
// L298N #2 -> right side (A = front-right, B = rear-right)
struct MotorPins { int en, in1, in2; bool invert; };
enum MotorIndex { M_FL = 0, M_RL, M_FR, M_RR, NUM_MOTORS };
static const MotorPins MOTORS[NUM_MOTORS] = {
  //  EN  IN1 IN2  invert
  {   4,   5,  6, false },   // front-left
  {   7,  15, 16, false },   // rear-left
  {  17,  18, 21, true  },   // front-right (mirrored mounting => usually inverted)
  {  10,  11, 12, true  },   // rear-right
};
static const bool MOTOR_IS_LEFT[NUM_MOTORS] = { true, true, false, false };

// L298N uses slow bipolar transistors: keep PWM low (1 kHz is a safe default).
#define MOTOR_PWM_FREQ    1000
#define MOTOR_PWM_BITS    10       // 0..1023
#define MOTOR_MIN_DUTY    0.18f    // below this the gear motors just hum; tune on the floor
#define DRIVE_RAMP_PER_MS 0.003f   // 0 -> full in ~330 ms (protects gearboxes & the battery)
#define SLOW_MODE_SCALE   0.4f

// ---------- Servo arm via PCA9685 ------------------------------------
#define I2C_SDA_PIN     8
#define I2C_SCL_PIN     9
#define PCA9685_ADDR    0x40      // default with no address jumpers soldered
#define PCA9685_OE_PIN  -1        // optional: wire OE to a GPIO to cut all servos; -1 = unused
#define PCA9685_OSC_HZ  25000000  // tune if measured 50 Hz is off (clones vary ~24-27 MHz)

// Servo spec per joint. range_deg = the travel the servo makes between
// min_us and max_us (check each datasheet; many DS3225/DS3245 come in
// 180 and 270 deg versions). Limits are in that same degree space.
struct ServoSpec {
  const char *name;
  uint8_t channel;     // PCA9685 output 0..15
  uint16_t min_us, max_us;
  float range_deg;
  float min_deg, max_deg, home_deg;
  float max_dps;       // speed at full stick, deg/sec
};
enum ServoIndex { SV_BASE = 0, SV_SHOULDER, SV_ELBOW, SV_WRIST_PITCH, SV_WRIST_ROLL, SV_GRIPPER, SV_AUX, NUM_SERVOS };
static const ServoSpec SERVOS[NUM_SERVOS] = {
  // name           ch  min_us max_us range  min   max  home  dps
  { "base",         0,  500,  2500,  180,    0,  180,   90,  60 },  // DS3225
  { "shoulder",     1,  500,  2500,  180,   20,  160,   90,  40 },  // DS3245SG
  { "elbow",        2,  500,  2500,  180,   10,  170,   90,  50 },  // DS3245SG
  { "wrist_pitch",  3,  500,  2500,  180,    0,  180,   90,  90 },  // FS5115M
  { "wrist_roll",   4,  600,  2400,  180,    0,  180,   90, 120 },  // FS5106B
  { "gripper",      5,  600,  2400,  120,   10,  100,   50, 150 },  // FS90
  { "aux",          6,  600,  2400,  120,    0,  120,   60, 120 },  // FS90 (spare / camera / 2nd gripper)
};

// ---------- Controls ---------------------------------------------------
#define STICK_DEADZONE       80    // out of 1000
#define FAILSAFE_TIMEOUT_MS  300   // stop motors if no packet for this long
#define WIFI_CHANNEL         1     // must match the ESP-NOW controller

// ---------- Browser controller (WiFi hotspot + WebSocket) ---------------
// The robot creates its own WiFi network. Join it from the Mac/PC, then open
// web/controller.html (or browse to http://192.168.4.1).
#define AP_SSID       "Bubblegum-Robot"
#define AP_PASSWORD   "bubblegum123"   // 8+ characters; change it!
#define WS_PORT       81
#define TELEMETRY_MS  200              // how often status is sent to the browser

// ---------- Status LED -------------------------------------------------
#define STATUS_LED_PIN       48    // RGB LED on S3-DevKitC v1.0 (38 on v1.1); -1 to disable
