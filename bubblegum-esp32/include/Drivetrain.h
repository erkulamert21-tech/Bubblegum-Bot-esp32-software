#pragma once
#include <Arduino.h>
#include "Config.h"

// Skid-steer drive: 4 independently driven motors, left pair + right pair,
// with slew-rate limiting so the gearboxes don't get shock-loaded.
class Drivetrain {
 public:
  void begin();
  void arcade(float throttle, float turn, float scale);  // inputs -1..1
  void stop();             // ramp to zero
  void emergencyStop();    // cut output immediately
  void update();           // call every loop
  float left() const { return out_[M_FL]; }
  float right() const { return out_[M_FR]; }

 private:
  void apply(int i, float v);
  float tgt_[NUM_MOTORS] = {0}, out_[NUM_MOTORS] = {0};
  uint32_t lastMs_ = 0;
};
