#ifndef UTILS_H
#define UTILS_H

#include <Arduino.h>
#include <math.h>

const float DEADZONE = 0.12f;

// Aplica zona muerta a un eje de joystick [-1.0, 1.0] y reescala suavemente
inline float applyDeadzone(float v, float deadzone = DEADZONE) {
  if (fabsf(v) < deadzone) return 0.0f;
  float sign = (v > 0.0f) ? 1.0f : -1.0f;
  return sign * (fabsf(v) - deadzone) / (1.0f - deadzone);
}

#endif
