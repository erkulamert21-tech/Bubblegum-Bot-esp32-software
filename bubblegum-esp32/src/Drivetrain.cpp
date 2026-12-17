#include "Drivetrain.h"
#include "Pwm.h"

static const uint32_t PWM_MAX = (1u << MOTOR_PWM_BITS) - 1;

void Drivetrain::begin() {
  for (int i = 0; i < NUM_MOTORS; i++) {
    pinMode(MOTORS[i].in1, OUTPUT);
    pinMode(MOTORS[i].in2, OUTPUT);
    pwm::attach(MOTORS[i].en, i, MOTOR_PWM_FREQ, MOTOR_PWM_BITS);  // LEDC ch 0..3
  }
  emergencyStop();
  lastMs_ = millis();
}

void Drivetrain::arcade(float throttle, float turn, float scale) {
  float l = throttle + turn, r = throttle - turn;
  float m = max(fabsf(l), fabsf(r));
  if (m > 1.0f) { l /= m; r /= m; }   // keep the turn ratio when saturated
  for (int i = 0; i < NUM_MOTORS; i++) tgt_[i] = (MOTOR_IS_LEFT[i] ? l : r) * scale;
}

void Drivetrain::stop() { for (auto &t : tgt_) t = 0; }

void Drivetrain::emergencyStop() {
  for (int i = 0; i < NUM_MOTORS; i++) { tgt_[i] = out_[i] = 0; apply(i, 0); }
}

void Drivetrain::update() {
  uint32_t now = millis();
  float step = DRIVE_RAMP_PER_MS * (now - lastMs_);
  lastMs_ = now;
  for (int i = 0; i < NUM_MOTORS; i++) {
    out_[i] += constrain(tgt_[i] - out_[i], -step, step);
    apply(i, out_[i]);
  }
}

void Drivetrain::apply(int i, float v) {
  const MotorPins &m = MOTORS[i];
  if (m.invert) v = -v;
  float mag = fabsf(v);
  if (mag < 0.01f) {                       // coast
    digitalWrite(m.in1, LOW); digitalWrite(m.in2, LOW);
    pwm::write(m.en, i, 0);
    return;
  }
  digitalWrite(m.in1, v > 0 ? HIGH : LOW);
  digitalWrite(m.in2, v > 0 ? LOW : HIGH);
  // Map 0..1 onto MIN_DUTY..1 so small stick moves actually move the robot
  float duty = MOTOR_MIN_DUTY + (1.0f - MOTOR_MIN_DUTY) * mag;
  pwm::write(m.en, i, (uint32_t)(duty * PWM_MAX));
}
