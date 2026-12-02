#ifndef BRAZOSERVOS_H
#define BRAZOSERVOS_H

#include <Arduino.h>
#include <BLEGamepadClient.h>
#include <ESP32Servo.h>
#include "Utils.h"

#define NUM_SERVOS 4
#define CONT_IDX   1

class BrazoServos {
  private:
    Servo servos[NUM_SERVOS];
    int servoPins[NUM_SERVOS];
    int servoAngle[NUM_SERVOS];
    int selectedServo;

    // Parámetros de movimiento
    float maxDegPerSec;
    int contStopUs;
    int contFwdUs;
    int contRevUs;
    int contDeadbandUs;

    // Estados previos de botones para detectar flanco de subida
    bool prevA, prevB, prevX, prevY;
    bool prevLB, prevRB;

    unsigned long lastUpdate;
    unsigned long lastPrint;

    void handleSelection(const XboxControlsState& s);
    void handleJoystickMove(float jy, float dt);
    void handleDpadFineTune(const XboxControlsState& s);

  public:
    BrazoServos(int pin0, int pin1, int pin2, int pin3,
                float _maxDegPerSec = 120.0f,
                int _contStopUs = 1500,
                int _contFwdUs = 500,
                int _contRevUs = 500,
                int _contDeadbandUs = 30);

    void begin();
    void failsafe();
    void update(const XboxControlsState& s);
};

BrazoServos::BrazoServos(int pin0, int pin1, int pin2, int pin3,
                         float _maxDegPerSec, int _contStopUs,
                         int _contFwdUs, int _contRevUs, int _contDeadbandUs) {
  servoPins[0] = pin0;
  servoPins[1] = pin1;
  servoPins[2] = pin2;
  servoPins[3] = pin3;

  for (int i = 0; i < NUM_SERVOS; i++) {
    servoAngle[i] = 0;
  }

  selectedServo = 0;
  maxDegPerSec = _maxDegPerSec;
  contStopUs = _contStopUs;
  contFwdUs = _contFwdUs;
  contRevUs = _contRevUs;
  contDeadbandUs = _contDeadbandUs;

  prevA = prevB = prevX = prevY = false;
  prevLB = prevRB = false;
  lastUpdate = 0;
  lastPrint = 0;
}

void BrazoServos::begin() {
  // Todos los servos van a 50Hz, asi que comparten UN solo timer (0).
  // Los motores del carro usan el timer 1 (ver Carro.h). No reservar
  // los 4 timers: eso dejaba sin timer libre al PWM de los motores y
  // el analogWrite() terminaba pisando la frecuencia de los servos.
  ESP32PWM::allocateTimer(0);

  for (int i = 0; i < NUM_SERVOS; i++) {
    servos[i].setPeriodHertz(50);
    servos[i].attach(servoPins[i], 500, 2400);
    Serial.printf("Servo %d pin %d attached=%d\n", i, servoPins[i], servos[i].attached());
    if (i == CONT_IDX) {
      servos[i].writeMicroseconds(contStopUs); // continuo: detenido
    } else {
      servos[i].write(0);                      // posicionales: 0 grados
    }
  }

  lastUpdate = millis();
  Serial.println("Servos 0,2,3 en 0 grados. Servo 1 continuo libre. Seleccionado: 0");
  Serial.println("A=servo0  B=servo1(cont)  X=servo2  Y=servo3  |  LB/RB = cambiar  |  stick derecho Y = mover");
}

void BrazoServos::failsafe() {
  servos[CONT_IDX].writeMicroseconds(contStopUs);
  prevA = prevB = prevX = prevY = false;
  prevLB = prevRB = false;
  lastUpdate = millis();
}

void BrazoServos::handleSelection(const XboxControlsState& s) {
  if (s.buttonA && !prevA) { selectedServo = 0; Serial.printf("Servo seleccionado: 0 (pin %d)\n", servoPins[0]); }
  if (s.buttonB && !prevB) { selectedServo = 1; Serial.printf("Servo seleccionado: 1 (cont pin %d)\n", servoPins[1]); }
  if (s.buttonX && !prevX) { selectedServo = 2; Serial.printf("Servo seleccionado: 2 (pin %d)\n", servoPins[2]); }
  if (s.buttonY && !prevY) { selectedServo = 3; Serial.printf("Servo seleccionado: 3 (pin %d)\n", servoPins[3]); }

  if (s.rightBumper && !prevRB) {
    selectedServo = (selectedServo + 1) % NUM_SERVOS;
    Serial.printf("Servo seleccionado: %d\n", selectedServo);
  }
  if (s.leftBumper && !prevLB) {
    selectedServo = (selectedServo + NUM_SERVOS - 1) % NUM_SERVOS;
    Serial.printf("Servo seleccionado: %d\n", selectedServo);
  }

  prevA = s.buttonA; prevB = s.buttonB; prevX = s.buttonX; prevY = s.buttonY;
  prevLB = s.leftBumper; prevRB = s.rightBumper;
}

void BrazoServos::handleJoystickMove(float jy, float dt) {
  if (selectedServo != CONT_IDX) {
    servos[CONT_IDX].writeMicroseconds(contStopUs); // continuo frenado si no está seleccionado
    if (jy != 0.0f) {
      servoAngle[selectedServo] += (int)roundf(jy * maxDegPerSec * dt);
      servoAngle[selectedServo] = constrain(servoAngle[selectedServo], 0, 180);
      servos[selectedServo].write(servoAngle[selectedServo]);
    }
  } else {
    if (jy != 0.0f) {
      int range = (jy > 0.0f) ? contFwdUs : contRevUs;
      int delta = (int)roundf(jy * range);
      if (abs(delta) < contDeadbandUs) {
        delta = (delta > 0) ? contDeadbandUs : -contDeadbandUs;
      }
      servos[CONT_IDX].writeMicroseconds(constrain(contStopUs + delta, 500, 2400));
    } else {
      servos[CONT_IDX].writeMicroseconds(contStopUs);
    }
  }
}

void BrazoServos::handleDpadFineTune(const XboxControlsState& s) {
  if (selectedServo != CONT_IDX) {
    if (s.dpadUp) {
      servoAngle[selectedServo] = constrain(servoAngle[selectedServo] + 1, 0, 180);
      servos[selectedServo].write(servoAngle[selectedServo]);
      delay(15);
    }
    if (s.dpadDown) {
      servoAngle[selectedServo] = constrain(servoAngle[selectedServo] - 1, 0, 180);
      servos[selectedServo].write(servoAngle[selectedServo]);
      delay(15);
    }
  } else {
    if (s.dpadUp) {
      servos[CONT_IDX].writeMicroseconds(constrain(contStopUs + 300, 500, 2400));
      delay(60);
      servos[CONT_IDX].writeMicroseconds(contStopUs);
    }
    if (s.dpadDown) {
      servos[CONT_IDX].writeMicroseconds(constrain(contStopUs - contRevUs, 500, 2400));
      delay(60);
      servos[CONT_IDX].writeMicroseconds(contStopUs);
    }
  }
}

void BrazoServos::update(const XboxControlsState& s) {
  handleSelection(s);

  unsigned long now = millis();
  float dt = (now - lastUpdate) / 1000.0f;
  lastUpdate = now;
  if (dt > 0.2f) dt = 0.02f;

  float jy = applyDeadzone(s.rightStickY);
  handleJoystickMove(jy, dt);
  handleDpadFineTune(s);

  if (now - lastPrint > 300) {
    lastPrint = now;
    Serial.printf("SEL=%d  ang=[%d,-,%d,%d]  joyR_Y=%.2f\n",
      selectedServo, servoAngle[0], servoAngle[2], servoAngle[3], s.rightStickY);
  }
}

#endif
