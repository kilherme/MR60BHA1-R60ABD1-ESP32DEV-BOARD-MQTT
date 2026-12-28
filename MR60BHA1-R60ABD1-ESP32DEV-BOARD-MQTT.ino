#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>
#include <BH1750.h>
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

// Pinos I2C para o BH1750 (padrão ESP32 WROOM; ajuste se usar ESP32-C3)
#define I2C_SDA 21
#define I2C_SCL 22

// Intervalos de publicação e tolerância
#define INTERVALO_PUBLICACAO_MS    1000
#define INTERVALO_ONDA_MS          200    // 1 ponto a cada 200 ms (5 Hz)
#define HISTERESE_AUSENCIA_MS      30000  // 30 segundos de tolerância antes de zerar presença

// Broker MQTT
#ifndef MQTT_HOST
#define MQTT_HOST "192.168.1.15"
#endif

#ifndef MQTT_PORT
#define MQTT_PORT 1883
#endif

#ifndef MQTT_CLIENT_ID
#define MQTT_CLIENT_ID "esp32-radar"
#endif

#ifndef MQTT_USERNAME
#define MQTT_USERNAME "SEU_USUARIO_MQTT"
#endif

#ifndef MQTT_PASSWORD
#define MQTT_PASSWORD "SUA_SENHA_MQTT"
#endif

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

// Sensor de Luminosidade BH1750
BH1750 lightMeter;
bool bh1750Ativo = false;

// Constantes do protocolo Seeed Studio MR60BHA1
#define FRAME_HEAD1       0x53
#define FRAME_HEAD2       0x59
#define FRAME_END1        0x54
#define FRAME_END2        0x43
#define CMD_HUMAN_PSE     0x80
#define CMD_BREATH_INF    0x81
#define CMD_HEART_INF     0x85

// ---------------------------------------------------------------------------
// Tópicos MQTT
// ---------------------------------------------------------------------------
const char* TOPICO_TIPORESPIRACAO  = "MR60BHA1/trespiracao";     // R / A / L / W
const char* TOPICO_BATIMENTOS      = "MR60BHA1/batimentos";
const char* TOPICO_RESPIRACAO      = "MR60BHA1/respiracao";
const char* TOPICO_ONDA_BATIMENTOS = "MR60BHA1/onda_batimentos"; // 0-255
const char* TOPICO_ONDA_RESPIRACAO = "MR60BHA1/onda_respiracao"; // 0-255
const char* TOPICO_PRESENCA        = "MR60BHA1/presenca";        // 0 / 1
const char* TOPICO_ESTADO_MOV      = "MR60BHA1/estado_movimento";// parado / movendo
const char* TOPICO_MOVIMENTO       = "MR60BHA1/movimento";
const char* TOPICO_DISTANCIA       = "MR60BHA1/distancia";
const char* TOPICO_POS_X           = "MR60BHA1/pos_x";
const char* TOPICO_POS_Y           = "MR60BHA1/pos_y";
const char* TOPICO_LUMINOSIDADE    = "MR60BHA1/luminosidade";    // lux
const char* TOPICO_JSON            = "MR60BHA1/estado";

// ---------------------------------------------------------------------------
// Filas circulares para suavizar o envio das ondas (200 ms)
// ---------------------------------------------------------------------------
struct FilaOnda {
  uint8_t dados[15];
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
// Estado mais recente lido do radar e sensores
// ---------------------------------------------------------------------------
struct EstadoRadar {
  bool     presenca           = false; // Estado consolidado (com histerese)
  bool     presencaRadar      = false; // Estado instantâneo bruto do sensor
  uint32_t inicioAusenciaMs   = 0;     // Momento em que o sensor relatou NOONE
  bool     movendo            = false;
  bool     temMov             = false;
  bool     temDist            = false;
  bool     temPos             = false;
  float    movimento          = 0;
  float    distancia          = 0;
  float    x = 0, y = 0, z = 0;
  float    luminosidade       = -1.0;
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

// Registra detecção humana instantânea e cancela contagem de ausência
void confirmarPresenca() {
  estado.presenca         = true;
  estado.presencaRadar    = true;
  estado.inicioAusenciaMs = 0;
}

// Verifica se a ausência já passou dos 30 segundos configurados
void atualizarHisteresePresenca() {
  if (estado.presenca && !estado.presencaRadar) {
    if (millis() - estado.inicioAusenciaMs >= HISTERESE_AUSENCIA_MS) {
      estado.presenca         = false;
      estado.movendo          = false;
      estado.temMov           = false;
      estado.movimento        = 0;
      estado.temDist          = false;
      estado.temPos           = false;
      estado.inicioAusenciaMs = 0;
      filaResp.limpar();
      filaBat.limpar();
      Serial.println("Ausencia confirmada apos 30s. Filas limpas.");
    }
  }
}

void publicaEstado() {
  if (bh1750Ativo && lightMeter.measurementReady()) {
    float lux = lightMeter.readLightLevel();
    if (lux >= 0) {
      estado.luminosidade = lux;
      publicaFloat(TOPICO_LUMINOSIDADE, estado.luminosidade, 1);
    }
  }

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

  char json[240];
  if (estado.presenca) {
    snprintf(json, sizeof(json),
             "{\"presenca\":1,\"movendo\":%d,\"movimento\":%.0f,"
             "\"distancia\":%.2f,\"x\":%.2f,\"y\":%.2f,\"z\":%.2f,"
             "\"luminosidade\":%.1f}",
             estado.movendo ? 1 : 0, estado.movimento,
             estado.distancia, estado.x, estado.y, estado.z,
             estado.luminosidade);
  } else {
    snprintf(json, sizeof(json),
             "{\"presenca\":0,\"movendo\":0,\"movimento\":0,"
             "\"distancia\":null,\"x\":null,\"y\":null,\"z\":null,"
             "\"luminosidade\":%.1f}",
             estado.luminosidade);
  }
  mqtt.publish(TOPICO_JSON, json);
}

// ---------------------------------------------------------------------------
// Parser unificado da UART (evita perda de pacotes)
// ---------------------------------------------------------------------------
void processarRadar() {
  static uint8_t msg[24];

  while (RadarSerial.available() >= 2) {
    if (RadarSerial.read() == FRAME_HEAD1) {
      if (RadarSerial.peek() == FRAME_HEAD2) {
        RadarSerial.read();

        size_t len = RadarSerial.readBytesUntil(FRAME_END2, msg, sizeof(msg) - 1);
        if (len < 6 || msg[len - 1] != FRAME_END1) continue;

        uint8_t control = msg[0];
        uint8_t command = msg[1];

        // 1. PRESENÇA, MOVIMENTO, DISTÂNCIA E POSIÇÃO (0x80)
        if (control == CMD_HUMAN_PSE) {
          switch (command) {
            case 0x01: // PRESENCE_INF
              if (msg[4] == 0x00) { // NOONE -> Inicia contagem de histerese
                if (estado.presencaRadar) {
                  estado.presencaRadar    = false;
                  estado.movendo          = false;
                  estado.inicioAusenciaMs = millis();
                }
              } else if (msg[4] == 0x01) { // SOMEONE
                confirmarPresenca();
              }
              break;

            case 0x02: // MOVE_INF
              if (msg[4] == 0x01) {
                confirmarPresenca();
                estado.movendo = false;
              } else if (msg[4] == 0x02) {
                confirmarPresenca();
                estado.movendo = true;
              }
              break;

            case 0x03: // BODY_SIG
              estado.movimento = msg[4];
              estado.temMov    = true;
              break;

            case 0x04: // DISTANCE
              estado.distancia = ((msg[4] << 8) | msg[5]) / 100.0;
              estado.temDist   = true;
              break;

            case 0x05: { // DIRECTIONS
              auto parseCoord = [](uint8_t hi, uint8_t lo) -> float {
                int16_t val = ((hi & 0x7F) << 8) | lo;
                if (hi & 0x80) val = -val;
                return val / 100.0;
              };
              estado.x = parseCoord(msg[4], msg[5]);
              estado.y = parseCoord(msg[6], msg[7]);
              estado.z = parseCoord(msg[8], msg[9]);
              estado.temPos = true;
              break;
            }
          }
        }

        // 2. RESPIRAÇÃO (0x81) - Processa enquanto houver presença (incluindo janela de histerese)
        else if (estado.presenca && control == CMD_BREATH_INF) {
          if (command == 0x01) { // TIPO DE RESPIRAÇÃO
            if (msg[4] == 0x01) mqtt.publish(TOPICO_TIPORESPIRACAO, "R");
            else if (msg[4] == 0x02) mqtt.publish(TOPICO_TIPORESPIRACAO, "A");
            else if (msg[4] == 0x03) mqtt.publish(TOPICO_TIPORESPIRACAO, "L");
            else if (msg[4] == 0x04) mqtt.publish(TOPICO_TIPORESPIRACAO, "W");
          } else if (command == 0x02) { // BREATH_VAL (RPM)
            mqtt.publish(TOPICO_RESPIRACAO, String(msg[4]).c_str());
          } else if (command == 0x05) { // BREATH_WAVE (5 pontos)

filaResp.adicionar(msg[4], msg[5], msg[6], msg[7], msg[8]);
}
}

          
// 3. BATIMENTOS CARDÍACOS (0x85)
else if (estado.presenca && control == CMD_HEART_INF) {
if (command == 0x02) { // HEART_RATE (BPM)
mqtt.publish(TOPICO_BATIMENTOS, String(msg[4]).c_str());
} else if (command == 0x05) { // HEART_RATE_WAVE (5 pontos)
filaBat.adicionar(msg[4], msg[5], msg[6], msg[7], msg[8]);
}
}
}
}
}
}


// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  Wire.begin(I2C_SDA, I2C_SCL);
  if (lightMeter.begin(BH1750::CONTINUOUS_HIGH_RES_MODE)) {
    bh1750Ativo = true;
  Serial.println("BH1750 inicializado com sucesso!");
  } else {
  Serial.println("Aviso: BH1750 nao encontrado. Verifique SDA/SCL e endereco (0x23/0x5C).");
  }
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
  Serial.println("\nWiFi conectado!");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());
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
    Serial.printf("Alive: %lu | Heap: %u | WiFi: %d | UART: %d | Lux: %.1f\n",
    millis(), ESP.getFreeHeap(), WiFi.status(),
    RadarSerial.available(), estado.luminosidade);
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
  
// Lê pacotes da serial e atualiza temporizador da histerese
  processarRadar();
  atualizarHisteresePresenca();
  
  // Despacha 1 ponto individual de cada onda a cada 200 ms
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

  
  // Publicação periódica do estado (inclui BH1750)
  if (millis() - ultimaPublicacao >= INTERVALO_PUBLICACAO_MS) {
    ultimaPublicacao = millis();
    publicaEstado();
  }
delay(5);
}
