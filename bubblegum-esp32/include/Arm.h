#pragma once
#include <stdint.h>
#include "Config.h"
#include "PCA9685.h"

// Velocity-style arm control: sticks/buttons set how fast each joint moves,
// the arm holds position when released. Angles are clamped to joint limits.
class Arm {
 public:
  bool begin();                             // false if PCA9685 not found
  void setVelocity(int servo, float unit);  // unit -1..1 of max_dps
  void stopAll();                           // hold current pose
  void goHome();                            // smoothly return to home pose
  void update();                            // call every loop
  float angle(int i) const { return angle_[i]; }

 private:
  void writeServo(int i, float deg);
  PCA9685 pca_;
  float angle_[NUM_SERVOS];
  float written_[NUM_SERVOS];
  float vel_[NUM_SERVOS] = {0};
  bool homing_ = false;
  uint32_t lastMs_ = 0;
};
