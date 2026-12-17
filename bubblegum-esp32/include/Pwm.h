#pragma once
#include <Arduino.h>
// Small wrapper so the code builds on both ESP32 Arduino core 2.x and 3.x,
// whose LEDC (PWM) APIs differ.
namespace pwm {
inline void attach(int pin, int channel, uint32_t freq, uint8_t bits) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  (void)channel;
  ledcAttach(pin, freq, bits);
#else
  ledcSetup(channel, freq, bits);
  ledcAttachPin(pin, channel);
#endif
}
inline void write(int pin, int channel, uint32_t duty) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  (void)channel;
  ledcWrite(pin, duty);
#else
  (void)pin;
  ledcWrite(channel, duty);
#endif
}
}  // namespace pwm
