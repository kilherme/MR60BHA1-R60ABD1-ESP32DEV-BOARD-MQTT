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
#define WIFI_PASSWORD "Senhadowifi"
#endif

// Intervalo (ms) de publicação dos valores de presença/posição/movimento
#define INTERVALO_PUBLICACAO_MS 1000

// Broker MQTT
PicoMQTT::Client mqtt("192.168.1.15");

// Radar UART1
HardwareSerial RadarSerial(1);
BreathHeart_60GHz radar = BreathHeart_60GHz(&RadarSerial);

// ---------------------------------------------------------------------------
// Tópicos MQTT
// ---------------------------------------------------------------------------
const char* TOPICO_TIPORESPIRACAO = "MR60BHA1/trespiracao";
const char* TOPICO_BATIMENTOS = "MR60BHA1/batimentos";
const char* TOPICO_RESPIRACAO = "MR60BHA1/respiracao";
const char* TOPICO_PRESENCA   = "MR60BHA1/presenca";          // 0 / 1
const char* TOPICO_ESTADO_MOV = "MR60BHA1/estado_movimento";  // parado / movendo
const char* TOPICO_MOVIMENTO  = "MR60BHA1/movimento";         // parâmetro do corpo
const char* TOPICO_DISTANCIA  = "MR60BHA1/distancia";         // metros
const char* TOPICO_POS_X      = "MR60BHA1/pos_x";             // metros
const char* TOPICO_POS_Y      = "MR60BHA1/pos_y";             // metros
const char* TOPICO_JSON       = "MR60BHA1/estado";            // tudo em um JSON

// ---------------------------------------------------------------------------
// Estado mais recente lido do radar
// ---------------------------------------------------------------------------
struct EstadoRadar {
  bool  presenca    = false;
  bool  movendo     = false;
  bool  temMov      = false;   // já recebeu algum valor de movimento?
  bool  temDist     = false;
  bool  temPos      = false;
  float movimento   = 0;
  float distancia   = 0;
  float x = 0, y = 0, z = 0;
} estado;

uint32_t ultimaPublicacao = 0;

// ---------------------------------------------------------------------------
// Auxiliares
// ---------------------------------------------------------------------------
void publicaFloat(const char* topico, float valor, int casas = 2) {
  char buf[16];
  snprintf(buf, sizeof(buf), "%.*f", casas, valor);
  mqtt.publish(topico, buf);
}

// Publica presença, movimento, distância e posição (individual + JSON)
void publicaEstado() {
  mqtt.publish(TOPICO_PRESENCA, estado.presenca ? "1" : "0");
  mqtt.publish(TOPICO_ESTADO_MOV, estado.movendo ? "movendo" : "parado");

  if (estado.temMov)  publicaFloat(TOPICO_MOVIMENTO, estado.movimento, 0);

  // Sem ninguém na área: distância e posição não fazem sentido
  if (estado.presenca) {
    if (estado.temDist) publicaFloat(TOPICO_DISTANCIA, estado.distancia);
    if (estado.temPos) {
      publicaFloat(TOPICO_POS_X, estado.x);
      publicaFloat(TOPICO_POS_Y, estado.y);
    }
  }

  // JSON único (bom para Home Assistant / Node-RED)
  char json[200];
  if (estado.presenca) {
    snprintf(json, sizeof(json),
             "{\"presenca\":1,\"movendo\":%d,\"movimento\":%.0f,"
             "\"distancia\":%.2f,\"x\":%.2f,\"y\":%.2f,\"z\":%.2f}",
             estado.movendo ? 1 : 0, estado.movimento,
             estado.distancia, estado.x, estado.y, estado.z);
  } else {
    snprintf(json, sizeof(json),
             "{\"presenca\":0,\"movendo\":0,\"movimento\":%.0f,"
             "\"distancia\":null,\"x\":null,\"y\":null,\"z\":null}",
             estado.movimento);
  }
  mqtt.publish(TOPICO_JSON, json);
}

// ---------------------------------------------------------------------------
void setup() {

  Serial.begin(115200);

  // Comunicação com o radar
RadarSerial.setRxBufferSize(2048);
RadarSerial.begin(115200, SERIAL_8N1, 16, 17);
RadarSerial.setTimeout(50);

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

// ---------------------------------------------------------------------------
void loop() {

static uint32_t lastDebug = 0;

if (millis() - lastDebug >= 5000) {
  lastDebug = millis();

  Serial.printf(
    "Alive: %lu | Heap: %u | WiFi: %d | UART: %d\n",
    millis(), ESP.getFreeHeap(),
    WiFi.status(), RadarSerial.available()
  );
}

static uint32_t lastReconnect = 0;

if (WiFi.status() != WL_CONNECTED) {
  if (millis() - lastReconnect >= 10000) {
    lastReconnect = millis();
    WiFi.reconnect();
  }
} else {
  mqtt.loop();
}

  // Mantém MQTT ativo e reconecta automaticamente
  mqtt.loop();

  // ---- Presença, movimento, distância e posição ---------------------------
  radar.HumanExis_Func();

  if (radar.sensor_report != 0x00) {
    switch (radar.sensor_report) {

      case NOONE:
        Serial.println("Ninguem na area.");
        estado.presenca = false;
        estado.movendo  = false;
        estado.temDist  = false;
        estado.temPos   = false;
        break;

      case SOMEONE:
        Serial.println("Alguem presente.");
        estado.presenca = true;
        break;

      case NONEPSE:
        Serial.println("Sem mensagens de atividade humana.");
        break;

      case STATION:
        Serial.println("Pessoa parada.");
        estado.presenca = true;
        estado.movendo  = false;
        break;

      case MOVE:
        Serial.println("Pessoa se movendo.");
        estado.presenca = true;
        estado.movendo  = true;
        break;

      case BODYVAL:
        estado.movimento = radar.bodysign_val;
        estado.temMov    = true;
        Serial.print("Movimento do corpo: ");
        Serial.println(estado.movimento, 0);
        break;

      case DISVAL:
        estado.distancia = radar.distance;
        estado.temDist   = true;
        Serial.print("Distancia: ");
        Serial.print(estado.distancia, 2);
        Serial.println(" m");
        break;

      case DIREVAL:
        estado.x = radar.Dir_x;
        estado.y = radar.Dir_y;
        estado.z = radar.Dir_z;
        estado.temPos = true;
        Serial.printf("Posicao -> X: %.2f m, Y: %.2f m, Z: %.2f m\n",
                      estado.x, estado.y, estado.z);
        break;
    }
  }

  // ---- Respiração e batimentos -------------------------------------------
  radar.Breath_Heart();

  if (radar.sensor_report != 0x00) {

    switch (radar.sensor_report) {

      // BATIMENTOS CARDÍACOS
      case HEARTRATEVAL: {
        int batimentos = radar.heart_rate;

        Serial.print("Batimentos: ");
        Serial.print(batimentos);
        Serial.println(" BPM");

        mqtt.publish(TOPICO_BATIMENTOS, String(batimentos).c_str());
        break;
      }

      // ONDA CARDÍACA
      case HEARTRATEWAVE:
        Serial.println("Leitura da onda cardiaca");
        break;

      // RESPIRAÇÃO NORMAL
      case BREATHNOR:
        Serial.println("Respiracao normal");
        mqtt.publish(TOPICO_TIPORESPIRACAO, "R");
        break;

      // RESPIRAÇÃO ACELERADA
      case BREATHRAPID:
        Serial.println("Respiracao acelerada");
        mqtt.publish(TOPICO_TIPORESPIRACAO, "A");
        break;

      // RESPIRAÇÃO LENTA
      case BREATHSLOW:
        Serial.println("Respiracao lenta");
        mqtt.publish(TOPICO_TIPORESPIRACAO, "L");
        break;

      // SEM INFORMAÇÃO RESPIRATÓRIA
      case BREATHNONE:
        Serial.println("Aguardando respiracao...");
        mqtt.publish(TOPICO_TIPORESPIRACAO, "W");
        break;

      // VALOR DA RESPIRAÇÃO
      case BREATHVAL: {
        int respiracao = radar.breath_rate;

        Serial.print("Respiracao: ");
        Serial.print(respiracao);
        Serial.println(" RPM");

        mqtt.publish(TOPICO_RESPIRACAO, String(respiracao).c_str());
        break;
      }

      // ONDA RESPIRATÓRIA
      case BREATHWAVE:
        Serial.println("Leitura da onda respiratoria");
        break;
    }
  }

  // ---- Publicação periódica do estado --------------------------------------
  if (millis() - ultimaPublicacao >= INTERVALO_PUBLICACAO_MS) {
    ultimaPublicacao = millis();
    publicaEstado();
  }

  delay(10);   // curto, para não estourar o buffer da UART do radar
}
