# MR60BHA1 / R60ABD1 – ESP32 Dev Board MQTT

Projeto de integração dos radares milimétricos **MR60BHA1 / R60ABD1** com a placa ESP32 DevKit V1, permitindo a aquisição de dados do sensor e sua disponibilização através do protocolo MQTT.

A comunicação com o radar é realizada via UART, enquanto o ESP32 utiliza Wi-Fi para conectar-se ao broker MQTT.

## Funcionalidades

- Comunicação serial UART com o radar milimétrico.
- Leitura e processamento dos dados disponibilizados pelo sensor.
- Conectividade Wi-Fi através do ESP32.
- Publicação de informações utilizando MQTT.
- Integração com brokers MQTT, como Mosquitto.
- Possibilidade de integração com sistemas de automação e monitoramento.

## Hardware utilizado

| Componente | Descrição |
|---|---|
| Microcontrolador | ESP32 DevKit V1 |
| Sensor | MR60BHA1 / R60ABD1 |
| Comunicação com radar | UART |
| Comunicação de rede | Wi-Fi |
| Protocolo de comunicação | MQTT |
| Broker MQTT | Mosquitto ou compatível |

## Diagrama de ligação

A comunicação entre o ESP32 e o radar utiliza a UART2.

| ESP32 DevKit V1 | Radar – Interface 1 |
|---|---|
| VIN (5V) | 5V |
| GND | GND |
| GPIO 17 (TX2) | RX |
| GPIO 16 (RX2) | TX |

**Atenção:**
- Alimentar o radar com 5V.
- Manter o GND comum entre os dispositivos.
- Confirmar que o sinal TX do radar utiliza nível lógico de 3,3V antes de conectá-lo ao ESP32.

## Bibliotecas necessárias

Para compilar o firmware, é necessário instalar as seguintes bibliotecas:

### 1. Seeed Studio MR60BHA1 Sensor

Biblioteca responsável pela comunicação serial e interpretação dos dados do radar.

Repositório oficial:

https://github.com/limengdu/Seeed-Studio-MR60BHA1-Sensor

Instalação:
1. Acesse o repositório.
2. Baixe o projeto em ZIP.
3. Abra o Arduino IDE.
4. Acesse **Sketch → Include Library → Add .ZIP Library**.
5. Selecione o arquivo ZIP baixado.

### 2. PicoMQTT

Biblioteca utilizada para implementar a comunicação MQTT no ESP32.

Repositório:

https://github.com/mlesniew/PicoMQTT

Instale a biblioteca seguindo o procedimento de instalação disponibilizado no repositório.

## Configuração

Antes de compilar e enviar o firmware para o ESP32, configure os parâmetros de conexão de acordo com sua rede.

Os parâmetros incluem:

- SSID da rede Wi-Fi.
- Senha da rede Wi-Fi.
- Endereço IP ou hostname do broker MQTT.
- Porta de comunicação MQTT.
- Parâmetros de publicação MQTT, conforme definidos no firmware.

### Broker MQTT

O projeto pode ser utilizado com brokers compatíveis com MQTT, como:

- Mosquitto
- Outros brokers MQTT compatíveis.

A configuração de autenticação deve corresponder à configuração do broker utilizado.

## Compilação e instalação

1. Abra o projeto no Arduino IDE.
2. Instale as bibliotecas necessárias.
3. Selecione a placa **ESP32 Dev Module**.
4. Configure os parâmetros de Wi-Fi e MQTT.
5. Selecione a porta serial correspondente ao ESP32.
6. Compile e carregue o firmware.

## Aplicações

Este projeto pode servir como base para:

- Monitoramento de frequência cardíaca.
- Monitoramento respiratório.
- Sistemas de monitoramento sem contato.
- Integração com Home Assistant.
- Sistemas de aquisição de dados via MQTT.
- Projetos de IoT e automação residencial.

## Referências

- [Seeed Studio – MR60BHA1 Sensor Library](https://github.com/limengdu/Seeed-Studio-MR60BHA1-Sensor)
- [PicoMQTT – MQTT Library for ESP8266/ESP32](https://github.com/mlesniew/PicoMQTT)

## Autor

**GitHub:** https://github.com/kilherme

## Projeto

https://github.com/kilherme/MR60BHA1-R60ABD1-ESP32DEV-BOARD-MQTT
