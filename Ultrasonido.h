#ifndef ULTRASONIDO_H
#define ULTRASONIDO_H

#include <Arduino.h>

class Ultrasonido {
  private:
    uint8_t trigPin, echoPin;
    unsigned long timeoutUs;

  public:
    Ultrasonido(uint8_t _trigPin, uint8_t _echoPin, unsigned long _timeoutUs = 25000);

    void begin();
    // Devuelve distancia en cm, o -1.0 si no hay eco (fuera de rango)
    float medirDistanciaCm();
};

Ultrasonido::Ultrasonido(uint8_t _trigPin, uint8_t _echoPin, unsigned long _timeoutUs) {
  trigPin = _trigPin;
  echoPin = _echoPin;
  timeoutUs = _timeoutUs;
}

void Ultrasonido::begin() {
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  digitalWrite(trigPin, LOW);
}

float Ultrasonido::medirDistanciaCm() {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  unsigned long duracion = pulseIn(echoPin, HIGH, timeoutUs);
  if (duracion == 0) return -1.0f;  // sin eco = fuera de rango
  return duracion * 0.0343f / 2.0f;
}

#endif
