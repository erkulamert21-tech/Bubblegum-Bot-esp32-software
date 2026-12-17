#pragma once
#include <Arduino.h>
#include <Wire.h>

// Minimal PCA9685 driver (no external library needed).
class PCA9685 {
 public:
  bool begin(uint8_t addr, uint32_t oscHz, float freqHz, int sda, int scl);
  void writeMicroseconds(uint8_t ch, float us);
  void off(uint8_t ch);   // stop pulses on a channel (servo goes limp)

 private:
  void write8(uint8_t reg, uint8_t val);
  uint8_t addr_ = 0x40;
  float usPerTick_ = 0;
};
