#include <Arduino.h>
#include <BLEGamepadClient.h>
#include "Utils.h"
#include "Carro.h"
#include "BrazoServos.h"
#include "Ultrasonido.h"

#define TELEMETRIA_ACTIVA 1
#include "Telemetria.h"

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
#define SERVO0_PIN 12 // posicional 180
#define SERVO1_PIN 14 // continuo libre
#define SERVO2_PIN 15 // posicional 180
#define SERVO3_PIN 13 // posicional 180

// ---------------- HC-SR04 ----------------
// TRIG debe ser salida, ECHO entrada (35 es solo-entrada, ideal para ECHO).
// OJO: ECHO entrega 5V -> baja a 3.3V con divisor (ej. 1k + 2k) o el ESP32 se daña.
#define SONAR_TRIG_PIN 5
#define SONAR_ECHO_PIN 35
#define DISTANCIA_MIN_CM 20.0f // frena avance si hay obstaculo mas cerca que esto
#define SONAR_PERIODO_MS 100   // leer cada 100 ms para no bloquear el loop

// ---------------- Telemetria WiFi (ESP32 -> Flask) ----------------
// Cambia estos 3 valores por los tuyos. El PC y el ESP32 en la misma red.
#define WIFI_SSID "Pixel_7853"
#define WIFI_PASS "01234567890"
#define SERVER_URL "http://10.102.60.82:5000"
#define TELE_PERIODO_MS 2000 // reportar cada 2 s (no saturar el HTTP)

// ---------------- Instancias ----------------
XboxController controller;
Carro carro(ENA, IN1, IN2, ENB, IN3, IN4);
BrazoServos brazo(SERVO0_PIN, SERVO1_PIN, SERVO2_PIN, SERVO3_PIN);
Ultrasonido sonar(SONAR_TRIG_PIN, SONAR_ECHO_PIN);
#if TELEMETRIA_ACTIVA
Telemetria tele(WIFI_SSID, WIFI_PASS, SERVER_URL);
#endif

float ultimaDistanciaCm = -1.0f;
unsigned long lastSonarMs = 0;
unsigned long lastTeleMs = 0;

unsigned long lastWaitPrint = 0;
bool wasConnected = false;

void setup()
{
    Serial.begin(115200);
    delay(500); // Dar tiempo a que el puerto serial estabilice al reiniciar

    Serial.println("\n--- Iniciando Sistema Carro + Brazo Servos ---");
    // IMPORTANTE: servos primero (timer 0 a 50 Hz), despues motores (timer 1).
    // Al reves, el PWM de los motores le pisaba la frecuencia a los servos
    // y los pines 12/14 dejaban de responder.
    brazo.begin();
    carro.begin();
    sonar.begin();

    controller.begin();
    Serial.println("BLE listo. Esperando mando Xbox...");

#if TELEMETRIA_ACTIVA
    tele.begin(); // WiFi para reportar al Flask (no bloquea el BLE si falla)
#endif
}

void loop()
{
    // Sonar + telemetria funcionan siempre, con o sin mando.
    // (pulseIn bloquea: se lee cada 100 ms, se reporta cada 2 s)
    if (millis() - lastSonarMs >= SONAR_PERIODO_MS)
    {
        lastSonarMs = millis();
        ultimaDistanciaCm = sonar.medirDistanciaCm();
        if (ultimaDistanciaCm < 0)
        {
            Serial.println("Sonar: fuera de rango");
        }
        else
        {
            Serial.printf("Sonar: %.1f cm\n", ultimaDistanciaCm);
        }
    }

#if TELEMETRIA_ACTIVA
    if (millis() - lastTeleMs >= TELE_PERIODO_MS)
    {
        lastTeleMs = millis();
        if (ultimaDistanciaCm >= 0 && tele.reportar(ultimaDistanciaCm))
        {
            Serial.println("Tele: distancia enviada al servidor");
        }
    }
#endif

    if (!controller.isConnected())
    {
        if (wasConnected)
        {
            Serial.println("Mando Xbox desconectado. Modo failsafe activado.");
            wasConnected = false;
        }
        carro.stop();     // failsafe: detiene motores del carro
        brazo.failsafe(); // failsafe: frena el servo continuo

        if (millis() - lastWaitPrint > 1500)
        {
            lastWaitPrint = millis();
            Serial.println("Esperando conexion del mando Xbox...");
        }
        delay(50);
        return;
    }

    if (!wasConnected)
    {
        Serial.println("¡Mando Xbox conectado!");
        wasConnected = true;
    }

    XboxControlsState s;
    controller.read(&s);

    // Traccion (Stick Izquierdo) con freno anti-colision solo en avance.
    // Atras/reversa siempre permitida para poder salir del obstaculo.
    float throttle = applyDeadzone(s.leftStickY) * -1.0f; // INVERT_Y = true
    bool obstaculo = (ultimaDistanciaCm > 0 && ultimaDistanciaCm < DISTANCIA_MIN_CM);

    if (obstaculo && throttle > 0.05f)
    {
        carro.stop();
        Serial.printf("Obstaculo a %.1f cm: avance bloqueado\n", ultimaDistanciaCm);
    }
    else
    {
        carro.update(s);
    }

    // Servos (Stick Derecho + Botones) siempre activos
    brazo.update(s);

    delay(10);
}
