#include "Arm.h"
#include <Arduino.h>

static const float HOME_DPS = 40.0f;   // speed when returning home

bool Arm::begin() {
  if (PCA9685_OE_PIN >= 0) { pinMode(PCA9685_OE_PIN, OUTPUT); digitalWrite(PCA9685_OE_PIN, LOW); }
  bool ok = pca_.begin(PCA9685_ADDR, PCA9685_OSC_HZ, 50.0f, I2C_SDA_PIN, I2C_SCL_PIN);
  // Servos jump to the home pose at power-up: start with the arm near home!
  for (int i = 0; i < NUM_SERVOS; i++) {
    angle_[i] = SERVOS[i].home_deg;
    written_[i] = -1;
    if (ok) writeServo(i, angle_[i]);
  }
  lastMs_ = millis();
  return ok;
}

void Arm::setVelocity(int i, float unit) {
  if (i < 0 || i >= NUM_SERVOS) return;
  vel_[i] = constrain(unit, -1.0f, 1.0f) * SERVOS[i].max_dps;
  if (unit != 0) homing_ = false;   // manual input cancels homing
}

void Arm::stopAll() { for (auto &v : vel_) v = 0; homing_ = false; }
void Arm::goHome()  { for (auto &v : vel_) v = 0; homing_ = true; }

void Arm::update() {
  uint32_t now = millis();
  float dt = (now - lastMs_) / 1000.0f;
  lastMs_ = now;
  for (int i = 0; i < NUM_SERVOS; i++) {
    const ServoSpec &s = SERVOS[i];
    float a = angle_[i];
    if (homing_) { float st = HOME_DPS * dt; a += constrain(s.home_deg - a, -st, st); }
    else         { a += vel_[i] * dt; }
    angle_[i] = constrain(a, s.min_deg, s.max_deg);
    if (fabsf(angle_[i] - written_[i]) >= 0.1f) writeServo(i, angle_[i]);  // skip redundant I2C writes
  }
}

void Arm::writeServo(int i, float deg) {
  const ServoSpec &s = SERVOS[i];
  float us = s.min_us + (s.max_us - s.min_us) * (deg / s.range_deg);
  pca_.writeMicroseconds(s.channel, us);
  written_[i] = deg;
}
