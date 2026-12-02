#ifndef CARRO_H
#define CARRO_H

#include <Arduino.h>
#include <BLEGamepadClient.h>
#include <ESP32Servo.h>  // se usa ESP32PWM para no pelear timers con los servos
#include "Utils.h"

// Motores en un timer LEDC distinto al de los servos (servos = timer 0).
#define CARRO_TIMER      1
#define CARRO_PWM_HZ     5000
#define CARRO_PWM_RES    8    // 0-255, igual que analogWrite

class Carro {
  private:
    uint8_t ena, in1, in2;
    uint8_t enb, in3, in4;
    int minPwm;
    bool invertY;
    bool invertX;
    ESP32PWM pwmA;
    ESP32PWM pwmB;

    void writeEnable(ESP32PWM& pwm, uint8_t pinEn, int duty);
    void setMotor(uint8_t pinIn1, uint8_t pinIn2, ESP32PWM& pwm, uint8_t pinEn, float speed);

  public:
    Carro(uint8_t _ena, uint8_t _in1, uint8_t _in2,
          uint8_t _enb, uint8_t _in3, uint8_t _in4,
          int _minPwm = 80, bool _invertY = true, bool _invertX = false);

    void begin();
    void stop();
    void driveArcade(float throttle, float turn);
    void update(const XboxControlsState& s);
};

Carro::Carro(uint8_t _ena, uint8_t _in1, uint8_t _in2,
             uint8_t _enb, uint8_t _in3, uint8_t _in4,
             int _minPwm, bool _invertY, bool _invertX) {
  ena = _ena; in1 = _in1; in2 = _in2;
  enb = _enb; in3 = _in3; in4 = _in4;
  minPwm = _minPwm;
  invertY = _invertY;
  invertX = _invertX;
}

void Carro::begin() {
  pinMode(in1, OUTPUT); pinMode(in2, OUTPUT);
  pinMode(in3, OUTPUT); pinMode(in4, OUTPUT);

  // Timer propio para traccion, separado del timer 0 de los servos (50 Hz).
  ESP32PWM::allocateTimer(CARRO_TIMER);
  pwmA.attachPin(ena, CARRO_PWM_HZ, CARRO_PWM_RES);
  pwmB.attachPin(enb, CARRO_PWM_HZ, CARRO_PWM_RES);
  stop();
}

void Carro::writeEnable(ESP32PWM& pwm, uint8_t pinEn, int duty) {
  (void)pinEn; // el pin ya quedo asociado con attachPin()
  pwm.write(duty);
}

void Carro::setMotor(uint8_t pinIn1, uint8_t pinIn2, ESP32PWM& pwm, uint8_t pinEn, float speed) {
  speed = constrain(speed, -1.0f, 1.0f);
  if (speed == 0.0f) {
    digitalWrite(pinIn1, LOW);
    digitalWrite(pinIn2, LOW);
    writeEnable(pwm, pinEn, 0);
    return;
  }
  digitalWrite(pinIn1, speed > 0.0f);
  digitalWrite(pinIn2, speed < 0.0f);
  int duty = minPwm + (int)(fabsf(speed) * (255 - minPwm));
  writeEnable(pwm, pinEn, duty);
}

void Carro::stop() {
  setMotor(in1, in2, pwmA, ena, 0.0f);
  setMotor(in3, in4, pwmB, enb, 0.0f);
}

void Carro::driveArcade(float throttle, float turn) {
  float left  = throttle + turn;
  float right = throttle - turn;

  float maxMag = max(fabsf(left), fabsf(right));
  if (maxMag > 1.0f) {
    left  /= maxMag;
    right /= maxMag;
  }

  setMotor(in1, in2, pwmA, ena, left);
  setMotor(in3, in4, pwmB, enb, right);
}

void Carro::update(const XboxControlsState& s) {
  float throttle = applyDeadzone(s.leftStickY) * (invertY ? -1.0f : 1.0f);
  float turn     = applyDeadzone(s.leftStickX) * (invertX ? -1.0f : 1.0f);
  driveArcade(throttle, turn);
}

#endif
