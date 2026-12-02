#include <Arduino.h>
#include <BLEGamepadClient.h>
#include "Utils.h"
#include "Carro.h"
#include "BrazoServos.h"

// ---------------- Pines del Carro (L298N) ----------------
// Lado izquierdo (canal A): 2 motores en paralelo
#define ENA 25 // B 
#define IN1 26 // P 
#define IN2 27 // G
// Lado derecho (canal B): 2 motores en paralelo (ENB reasignado al pin 18 para liberar el 14)
#define ENB 18 // O 
#define IN3 32 // Y 
#define IN4 33 // BR  

// ---------------- Pines de los 4 Servos ----------------
#define SERVO0_PIN 12  // posicional 180
#define SERVO1_PIN 14  // continuo libre
#define SERVO2_PIN 15  // posicional 180
#define SERVO3_PIN 13  // posicional 180

// ---------------- Instancias ----------------
XboxController controller;
Carro carro(ENA, IN1, IN2, ENB, IN3, IN4);
BrazoServos brazo(SERVO0_PIN, SERVO1_PIN, SERVO2_PIN, SERVO3_PIN);

unsigned long lastWaitPrint = 0;
bool wasConnected = false;

void setup() {
  Serial.begin(115200);
  delay(500); // Dar tiempo a que el puerto serial estabilice al reiniciar

  Serial.println("\n--- Iniciando Sistema Carro + Brazo Servos ---");
  // IMPORTANTE: servos primero (timer 0 a 50 Hz), despues motores (timer 1).
  // Al reves, el PWM de los motores le pisaba la frecuencia a los servos
  // y los pines 12/14 dejaban de responder.
  brazo.begin();
  carro.begin();

  controller.begin();
  Serial.println("BLE listo. Esperando mando Xbox...");
}

void loop() {
  if (!controller.isConnected()) {
    if (wasConnected) {
      Serial.println("Mando Xbox desconectado. Modo failsafe activado.");
      wasConnected = false;
    }
    carro.stop();     // failsafe: detiene motores del carro
    brazo.failsafe(); // failsafe: frena el servo continuo

    if (millis() - lastWaitPrint > 1500) {
      lastWaitPrint = millis();
      Serial.println("Esperando conexion del mando Xbox...");
    }
    delay(50);
    return;
  }

  if (!wasConnected) {
    Serial.println("¡Mando Xbox conectado!");
    wasConnected = true;
  }

  XboxControlsState s;
  controller.read(&s);

  // Actualizar tracción del carro (Stick Izquierdo) y servos (Stick Derecho + Botones)
  carro.update(s);
  brazo.update(s);

  delay(10);
}
