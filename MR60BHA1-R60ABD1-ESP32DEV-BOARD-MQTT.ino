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

// Intervalos de publicação
#define INTERVALO_PUBLICACAO_MS 1000
#define INTERVALO_ONDA_MS       200  // 1 ponto a cada 200 ms (5 Hz)

// Broker MQTT (credenciais definidas em config.h)
#ifndef MQTT_HOST
#define MQTT_HOST "192.168.1.15"
#endif

#ifndef MQTT_PORT
#define MQTT_PORT 1883
#endif

#ifndef MQTT_CLIENT_ID
#define MQTT_CLIENT_ID "esp32c3-radar"
#endif

#ifndef MQTT_USERNAME
#define MQTT_USERNAME "SEU_USUARIO_MQTT"
#endif

#ifndef MQTT_PASSWORD
#define MQTT_PASSWORD "SUA_SENHA_MQTT"
#endif

// PicoMQTT::Client(host, port, client_id, username, password)
PicoMQTT::Client mqtt(
  MQTT_HOST,
  MQTT_PORT,
  MQTT_CLIENT_ID,
  MQTT_USERNAME,
  MQTT_PASSWORD
);

// Radar UART1
HardwareSerial RadarSerial(1);
BreathHeart_60GHz radar = BreathHeart_60GHz(&RadarSerial);

// ---------------------------------------------------------------------------
// Tópicos MQTT
// ---------------------------------------------------------------------------
const char* TOPICO_BATIMENTOS      = "MR60BHA1/batimentos";
const char* TOPICO_RESPIRACAO      = "MR60BHA1/respiracao";
const char* TOPICO_ONDA_BATIMENTOS = "MR60BHA1/onda_batimentos"; // 1 ponto (0-255, centro 128)
const char* TOPICO_ONDA_RESPIRACAO = "MR60BHA1/onda_respiracao"; // 1 ponto (0-255, centro 128)
const char* TOPICO_PRESENCA        = "MR60BHA1/presenca";        // 0 / 1
const char* TOPICO_ESTADO_MOV      = "MR60BHA1/estado_movimento";// parado / movendo
const char* TOPICO_MOVIMENTO       = "MR60BHA1/movimento";       // parâmetro do corpo
const char* TOPICO_DISTANCIA       = "MR60BHA1/distancia";       // metros
const char* TOPICO_POS_X           = "MR60BHA1/pos_x";           // metros
const char* TOPICO_POS_Y           = "MR60BHA1/pos_y";           // metros
const char* TOPICO_JSON            = "MR60BHA1/estado";          // tudo em um JSON

// ---------------------------------------------------------------------------
// Filas circulares não-bloqueantes para suavizar o envio das ondas (200 ms)
// ---------------------------------------------------------------------------
struct FilaOnda {
  uint8_t dados[15]; // Comporta até 3 pacotes (3 segundos) sem perda
  uint8_t inicio = 0;
  uint8_t fim    = 0;
  uint8_t qtd    = 0;

void limpar() {
    inicio = 0;
    fim    = 0;
    qtd    = 0;
  }

  void adicionar(uint8_t v1, uint8_t v2, uint8_t v3, uint8_t v4, uint8_t v5) {
    uint8_t pts[5] = {v1, v2, v3, v4, v5};
    for (int i = 0; i < 5; i++) {
      if (qtd < 15) {
        dados[fim] = pts[i];
        fim = (fim + 1) % 15;
        qtd++;
      }
    }
  }

  bool retirar(uint8_t &valor) {
    if (qtd == 0) return false;
    valor = dados[inicio];
    inicio = (inicio + 1) % 15;
    qtd--;
    return true;
  }
} filaResp, filaBat;

uint32_t ultimoEnvioOnda = 0;

// ---------------------------------------------------------------------------
// Estado mais recente lido do radar
// ---------------------------------------------------------------------------
struct EstadoRadar {
  bool  presenca    = false;
  bool  movendo     = false;
  bool  temMov      = false;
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

void publicaEstado() {
  mqtt.publish(TOPICO_PRESENCA, estado.presenca ? "1" : "0");
  mqtt.publish(TOPICO_ESTADO_MOV, estado.movendo ? "movendo" : "parado");

  if (estado.temMov) publicaFloat(TOPICO_MOVIMENTO, estado.movimento, 0);

  if (estado.presenca) {
    if (estado.temDist) publicaFloat(TOPICO_DISTANCIA, estado.distancia);
    if (estado.temPos) {
      publicaFloat(TOPICO_POS_X, estado.x);
      publicaFloat(TOPICO_POS_Y, estado.y);
    }
  }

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

  RadarSerial.setRxBufferSize(2048);
  RadarSerial.begin(115200, SERIAL_8N1, 16, 17);
  RadarSerial.setTimeout(50);

  Serial.println("Inicializando radar em modo tempo real...");
  delay(500);
  radar.ModeSelect_fuc(1);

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

  mqtt.connected_callback = [] {
    Serial.println("MQTT conectado!");
  };

  mqtt.disconnected_callback = [] {
    Serial.println("MQTT desconectado!");
  };

  mqtt.connection_failure_callback = [] {
    Serial.println("Falha ao conectar ao MQTT. Verifique broker, usuário e senha.");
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

  // ---- Presença, movimento, distância e posição ---------------------------
  radar.HumanExis_Func();

  if (radar.sensor_report != 0x00) {
    switch (radar.sensor_report) {
      case NOONE:
        estado.presenca = false;
        estado.movendo  = false;
        estado.temMov   = false;
        estado.temDist  = false;
        estado.temPos   = false;
        filaResp.limpar(); // Descarta pontos pendentes imediatamente
        filaBat.limpar();
        break;

      case SOMEONE:
        estado.presenca = true;
        break;

      case STATION:
        estado.presenca = true;
        estado.movendo  = false;
        break;

      case MOVE:
        estado.presenca = true;
        estado.movendo  = true;
        break;

      case BODYVAL:
        estado.movimento = radar.bodysign_val;
        estado.temMov    = true;
        break;

      case DISVAL:
        estado.distancia = radar.distance;
        estado.temDist   = true;
        break;

      case DIREVAL:
        estado.x = radar.Dir_x;
        estado.y = radar.Dir_y;
        estado.z = radar.Dir_z;
        estado.temPos = true;
        break;
    }
  }

  // ---- Respiração e batimentos (só processa se houver presença) ----------
  radar.Breath_Heart();

  if (estado.presenca && radar.sensor_report != 0x00) {
    switch (radar.sensor_report) {
      case HEARTRATEVAL: {
        int batimentos = radar.heart_rate;
        mqtt.publish(TOPICO_BATIMENTOS, String(batimentos).c_str());
        break;
      }

      case HEARTRATEWAVE:
        filaBat.adicionar(radar.heart_point_1, radar.heart_point_2,
                          radar.heart_point_3, radar.heart_point_4,
                          radar.heart_point_5);
        break;

      case BREATHVAL: {
        int respiracao = radar.breath_rate;
        mqtt.publish(TOPICO_RESPIRACAO, String(respiracao).c_str());
        break;
      }

      case BREATHWAVE:
        filaResp.adicionar(radar.breath_point_1, radar.breath_point_2,
                           radar.breath_point_3, radar.breath_point_4,
                           radar.breath_point_5);
        break;
    }
  }

  // ---- Despacha 1 ponto individual de cada onda a cada 200 ms -------------
  if (millis() - ultimoEnvioOnda >= INTERVALO_ONDA_MS) {
    ultimoEnvioOnda = millis();

    if (estado.presenca) {
      uint8_t ponto;
      char buf[8];

      if (filaResp.retirar(ponto)) {
        snprintf(buf, sizeof(buf), "%u", ponto);
        mqtt.publish(TOPICO_ONDA_RESPIRACAO, buf);
      }

      if (filaBat.retirar(ponto)) {
        snprintf(buf, sizeof(buf), "%u", ponto);
        mqtt.publish(TOPICO_ONDA_BATIMENTOS, buf);
      }
    }
  }


  // ---- Publicação periódica do estado --------------------------------------
  if (millis() - ultimaPublicacao >= INTERVALO_PUBLICACAO_MS) {
    ultimaPublicacao = millis();
    publicaEstado();
  }

  delay(10); // Mantém o loop rápido para não perder bytes da UART
}
