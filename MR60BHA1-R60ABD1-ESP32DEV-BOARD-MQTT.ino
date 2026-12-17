
#include <Arduino.h>
#include <WiFi.h>
#include <60ghzbreathheart.h>
#include <PicoMQTT.h>

#if __has_include("config.h")
#include "config.h"
#endif

#ifndef WIFI_SSID
#define WIFI_SSID "NomeDoWifi"
#endif

#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD "senhadowifi"
#endif

// Broker MQTT
PicoMQTT::Client mqtt("192.168.1.15");//ip ou enereço do broker

// Radar UART1
HardwareSerial RadarSerial(1);
BreathHeart_60GHz radar = BreathHeart_60GHz(&RadarSerial);

// Tópicos MQTT
const char* TOPICO_BATIMENTOS = "MR60BHA1/batimentos";
const char* TOPICO_RESPIRACAO = "MR60BHA1/respiracao";

void setup() {

  Serial.begin(115200);

  // Comunicação com o radar
  RadarSerial.begin(115200, SERIAL_8N1, 16, 17);

  Serial.println("Inicializando radar...");

  // WiFi
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("Conectando ao WiFi");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi conectado!");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());

  // MQTT
  mqtt.connected_callback = [] {
    Serial.println("MQTT conectado!");
  };

  mqtt.disconnected_callback = [] {
    Serial.println("MQTT desconectado!");
  };

  mqtt.begin();
}

void loop() {

  // Mantém MQTT ativo e reconecta automaticamente
  mqtt.loop();

  // Atualiza leitura do radar
  radar.Breath_Heart();

  if (radar.sensor_report != 0x00) {

    switch (radar.sensor_report) {

      // BATIMENTOS CARDÍACOS
      case HEARTRATEVAL: {

        int batimentos = radar.heart_rate;

        Serial.print("Batimentos: ");
        Serial.print(batimentos);
        Serial.println(" BPM");

        String mensagem = String(batimentos);

        mqtt.publish(TOPICO_BATIMENTOS, mensagem.c_str());

        Serial.println("Batimentos enviados MQTT");

        break;
      }

      // ONDA CARDÍACA
      case HEARTRATEWAVE:

        Serial.println("Leitura da onda cardiaca");

        break;

      // RESPIRAÇÃO NORMAL
      case BREATHNOR:

        Serial.println("Respiração normal");

        break;

      // RESPIRAÇÃO ACELERADA
      case BREATHRAPID:

        Serial.println("Respiração acelerada");

        break;

      // RESPIRAÇÃO LENTA
      case BREATHSLOW:

        Serial.println("Respiração lenta");

        break;

      // SEM INFORMAÇÃO RESPIRATÓRIA
      case BREATHNONE:

        Serial.println("Aguardando respiração...");

        break;

      // VALOR DA RESPIRAÇÃO
      case BREATHVAL: {

        int respiracao = radar.breath_rate;

        Serial.print("Respiração: ");
        Serial.print(respiracao);
        Serial.println(" RPM");

        String mensagem = String(respiracao);

        mqtt.publish(TOPICO_RESPIRACAO, mensagem.c_str());

        Serial.println("Respiração enviada MQTT");

        break;
      }

      // ONDA RESPIRATÓRIA
      case BREATHWAVE:

        Serial.println("Leitura da onda respiratoria");

        break;
    }
  }

  delay(50);
}
