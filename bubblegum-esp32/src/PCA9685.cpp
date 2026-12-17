#include "PCA9685.h"

static const uint8_t MODE1 = 0x00, MODE2 = 0x01, LED0_ON_L = 0x06, PRESCALE = 0xFE;

void PCA9685::write8(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(addr_);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission();
}

bool PCA9685::begin(uint8_t addr, uint32_t oscHz, float freqHz, int sda, int scl) {
  addr_ = addr;
  Wire.begin(sda, scl, 400000);
  Wire.beginTransmission(addr_);
  if (Wire.endTransmission() != 0) return false;        // board not found

  int prescale = (int)roundf(oscHz / (4096.0f * freqHz)) - 1;
  prescale = constrain(prescale, 3, 255);
  write8(MODE1, 0x10);              // sleep (required to change prescale)
  write8(PRESCALE, (uint8_t)prescale);
  write8(MODE1, 0x20);              // wake, auto-increment
  delay(1);
  write8(MODE1, 0xA0);              // restart + auto-increment
  write8(MODE2, 0x04);              // totem-pole outputs
  float realHz = oscHz / (4096.0f * (prescale + 1));
  usPerTick_ = 1e6f / realHz / 4096.0f;
  return true;
}

void PCA9685::writeMicroseconds(uint8_t ch, float us) {
  uint16_t off = (uint16_t)constrain(us / usPerTick_, 0.0f, 4095.0f);
  Wire.beginTransmission(addr_);
  Wire.write(LED0_ON_L + 4 * ch);
  Wire.write(0); Wire.write(0);                  // ON at tick 0
  Wire.write(off & 0xFF); Wire.write(off >> 8);  // OFF tick
  Wire.endTransmission();
}

void PCA9685::off(uint8_t ch) {
  Wire.beginTransmission(addr_);
  Wire.write(LED0_ON_L + 4 * ch);
  Wire.write(0); Wire.write(0); Wire.write(0); Wire.write(0x10);  // full OFF
  Wire.endTransmission();
}
