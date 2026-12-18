# MR60BHA1 / R60ABD1 – ESP32 DevKit V1 MQTT

Projeto de integração dos sensores de radar milimétrico **MR60BHA1 / R60ABD1** com o microcontrolador ESP32 DevKit V1.

O firmware realiza a leitura dos dados de frequência cardíaca e respiratória através da comunicação serial UART e publica os valores em um broker MQTT sem autenticação utilizando conexão Wi-Fi.

O objetivo é disponibilizar os dados do radar para sistemas de monitoramento, automação residencial e aplicações IoT.

## Funcionalidades

- Comunicação UART com o radar milimétrico.
- Leitura de frequência cardíaca (BPM).
- Leitura de frequência respiratória (RPM).
- Conexão Wi-Fi em modo cliente (Station).
- Publicação dos dados via MQTT.
- Monitoramento da conexão MQTT pelo Serial Monitor.
- Reconexão gerenciada pelo loop da biblioteca MQTT.

## Hardware utilizado

| Componente | Descrição |
|---|---|
| Microcontrolador | ESP32 DevKit V1 |
| Sensor | MR60BHA1 / R60ABD1 |
| Comunicação | UART |
| Rede | Wi-Fi 2.4 GHz |
| Protocolo | MQTT |
| Broker | Mosquitto ou compatível |

## Diagrama de ligação

A comunicação serial utiliza a UART1 do ESP32, com os pinos configurados por software.

| ESP32 DevKit V1 | Radar – Interface 1 |
|---|---|
| VIN (5V) | 5V |
| GND | GND |
| GPIO 17 (TX) | RX |
| GPIO 16 (RX) | TX |

**Observações:**
- Os pinos do radar são 2,00mm por isso é necessário cabos 2,00mm para 2,54mm

## Bibliotecas necessárias

O projeto depende de duas bibliotecas:

### 1. Seeed Studio MR60BHA1 Sensor

Responsável pela comunicação com o radar e interpretação dos dados de frequência cardíaca e respiratória.

Repositório:

https://github.com/limengdu/Seeed-Studio-MR60BHA1-Sensor

O firmware utiliza a biblioteca através do cabeçalho:

`60ghzbreathheart.h`

### 2. PicoMQTT

Biblioteca responsável pela comunicação MQTT entre o ESP32 e o broker.

Repositório:

https://github.com/mlesniew/PicoMQTT

Cabeçalho utilizado:

`PicoMQTT.h`

As duas bibliotecas precisam estar instaladas no Arduino IDE antes da compilação.

## Configuração do projeto

### Wi-Fi

As configurações de rede são definidas pelas variáveis:

```cpp
#define WIFI_SSID "NomeDoWifi"
#define WIFI_PASSWORD "senhadowifi"
```

Também é possível utilizar um arquivo `config.h` para definir essas informações.

Exemplo:

```cpp
#define WIFI_SSID "MinhaRede"
#define WIFI_PASSWORD "MinhaSenha"
```

O firmware verifica a existência de `config.h` e utiliza essas configurações quando disponíveis.

### Broker MQTT

O endereço IP do broker é definido diretamente no código:

```cpp
PicoMQTT::Client mqtt("192.168.1.15");
```

Altere o endereço para o IP ou hostname do seu servidor MQTT.

O firmware apresentado não configura autenticação por usuário e senha.

## Tópicos MQTT

O projeto publica dois tópicos:

| Tópico | Informação | Unidade |
|---|---|---|
| `MR60BHA1/batimentos` | Frequência cardíaca | BPM |
| `MR60BHA1/respiracao` | Frequência respiratória | RPM |
| `MR60BHA1/distancia`  | Distância do Sensor | metros |
| `MR60BHA1/movimento`  | Índice de Movimento | - |
| `MR60BHA1/pos_x`  | Posição X | - |
| `MR60BHA1/pos_y`  | Posição Y | - |

### Exemplo de mensagens

Frequência cardíaca:

```text
Tópico: MR60BHA1/batimentos
Payload: 75
```

Frequência respiratória:

```text
Tópico: MR60BHA1/respiracao
Payload: 16
```

Os valores são enviados como texto contendo números inteiros, sem JSON.

**Importante:** os eventos de onda cardíaca, onda respiratória e classificação do estado respiratório são identificados no firmware, mas não são publicados via MQTT nesta versão. Somente os valores de frequência cardíaca e respiratória são publicados.

## Monitoramento MQTT

É possível acompanhar as mensagens utilizando MQTT Explorer ou Mosquitto.

Exemplo de assinatura de todos os tópicos:

```bash
mosquitto_sub -h 192.168.1.15 -t "MR60BHA1/#" -v
```

Para acompanhar somente os batimentos:

```bash
mosquitto_sub -h 192.168.1.15 -t "MR60BHA1/batimentos" -v
```

Para acompanhar somente a respiração:

```bash
mosquitto_sub -h 192.168.1.15 -t "MR60BHA1/respiracao" -v
```

Substitua o endereço IP pelo endereço do seu broker MQTT.

## Instalação e compilação

1. Instale o Arduino IDE.
2. Instale o suporte às placas ESP32.
3. Instale a biblioteca Seeed Studio MR60BHA1 Sensor.
4. Instale a biblioteca PicoMQTT.
5. Abra o arquivo `MR60BHA1-R60ABD1-ESP32DEV-BOARD-MQTT.ino`.
6. Configure o Wi-Fi.
7. Configure o endereço IP do broker MQTT.
8. Selecione a placa ESP32 Dev Module.
9. Compile e carregue o firmware.

## Aplicações

Este projeto pode ser utilizado como base para:

- Monitoramento de frequência cardíaca sem contato.
- Monitoramento de frequência respiratória.
- Integração com Home Assistant.
- Sistemas de aquisição de dados IoT.
- Monitoramento de ambientes.
- Projetos de automação residencial utilizando MQTT.

**Nota:** os valores fornecidos pelo radar são dados de sensores e não devem ser considerados medições médicas ou diagnósticos clínicos.

## Referências

- [Seeed Studio – MR60BHA1 Sensor Library](https://github.com/limengdu/Seeed-Studio-MR60BHA1-Sensor)
- [PicoMQTT – MQTT Library](https://github.com/mlesniew/PicoMQTT)
- [Eclipse Mosquitto](https://mosquitto.org/)

## Autor

GitHub: https://github.com/kilherme

## Repositório

https://github.com/kilherme/MR60BHA1-R60ABD1-ESP32DEV-BOARD-MQTT
