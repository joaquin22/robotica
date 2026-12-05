#ifndef TELEMETRIA_H
#define TELEMETRIA_H

// Cliente WiFi opcional para reportar el HC-SR04 al servidor Flask (solo envio).
// Requiere librerias: WiFi, HTTPClient.
// Por defecto APAGADO para no interferir con el BLE del mando.
//
// Para activarlo en carro_servos.ino:
//   #define TELEMETRIA_ACTIVA 1
//   #include "Telemetria.h"
//   Telemetria tele("TU_WIFI", "TU_CLAVE", "http://192.168.1.50:5000");
//   tele.begin();  // en setup()
//   tele.reportar(distanciaCm);  // cada 1-2 s, no en cada loop

#include <Arduino.h>

#if TELEMETRIA_ACTIVA
#include <WiFi.h>
#include <HTTPClient.h>

class Telemetria
{
private:
    String ssid, pass, server;
    unsigned long lastSend = 0;

public:
    Telemetria(const char *_ssid, const char *_pass, const char *_server)
        : ssid(_ssid), pass(_pass), server(_server) {}

    void begin()
    {
        WiFi.mode(WIFI_STA);
        WiFi.begin(ssid.c_str(), pass.c_str());
        Serial.printf("WiFi conectando a '%s'...\n", ssid.c_str());
        unsigned long t0 = millis();
        while (WiFi.status() != WL_CONNECTED && millis() - t0 < 10000)
            delay(250);
        if (WiFi.status() == WL_CONNECTED)
        {
            Serial.println("WiFi OK: " + WiFi.localIP().toString() +
                           "  RSSI=" + String(WiFi.RSSI()));
        }
        else
        {
            Serial.printf("WiFi FALLO (status=%d, ssid='%s'). Sigo solo con BLE.\n",
                          (int)WiFi.status(), ssid.c_str());
        }
        Serial.println("Servidor Flask: " + server);
    }

    bool conectado() { return WiFi.status() == WL_CONNECTED; }

    // Enviar distancia al servidor. Devuelve true si el POST fue 201.
    // code -1 = no se pudo conectar (IP mal, otra red, Flask apagado o firewall).
    bool reportar(float distanciaCm, const char *dispositivo = "esp32")
    {
        if (!conectado())
        {
            Serial.println("Tele: sin WiFi, no envio");
            return false;
        }
        if (distanciaCm < 0)
            return false;
        String url = server + "/api/distancia";
        HTTPClient http;
        http.begin(url);
        http.addHeader("Content-Type", "application/json");
        http.setTimeout(5000);
        String body = String("{\"distancia_cm\":") + distanciaCm +
                      ",\"dispositivo\":\"" + dispositivo + "\"}";
        int code = http.POST(body);
        if (code < 0)
        {
            Serial.printf("Tele POST fallo: %s (%d)\n  url=%s\n",
                          http.errorToString(code).c_str(), code, url.c_str());
        }
        else
        {
            Serial.printf("Tele POST code=%d url=%s\n", code, url.c_str());
        }
        http.end();
        return code == 201;
    }
};

#endif // TELEMETRIA_ACTIVA
#endif
