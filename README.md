# MR60BHA1 / R60ABD1 – ESP32 DevKit V1 MQTT

Projeto de integração dos sensores de radar milimétrico **MR60BHA1 / R60ABD1** com o microcontrolador ESP32 DevKit V1.

O firmware realiza a leitura dos dados de frequência cardíaca e respiratória através da comunicação serial UART e publica os valores em um broker MQTT sem autenticação utilizando conexão Wi-Fi.

O objetivo é disponibilizar os dados do radar para sistemas de monitoramento, automação residencial e aplicações IoT. Pode ser para monitoramento do sono e acompanhamento de pessoas acamadas.

*Feito com ChatGPT, Claude, Deepseek e Google AI Studio

![Painel de monitoramento no aplicativo IoT MQTT Panel](iot-mqtt-panel.jpg)

*Exemplo de painel no aplicativo **IoT MQTT Panel** exibindo batimentos, respiração e distância do radar em tempo real.*

## Funcionalidades

- Comunicação UART com o radar milimétrico.
- Leitura de frequência cardíaca (BPM).
- Leitura de frequência respiratória (RPM).
- Conexão Wi-Fi em modo cliente (Station).
- Publicação dos dados via MQTT.
- Monitoramento da conexão MQTT pelo Serial Monitor.
- Reconexão gerenciada pelo loop da biblioteca MQTT.
- Visualização dos dados em gráficos no celular com o aplicativo IoT MQTT Panel (recomendado).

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

O projeto publica os seguintes tópicos:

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

### Aplicativo : IoT MQTT Panel

Para acompanhar os dados direto no celular, com gráficos em tempo real, recomendo o aplicativo **IoT MQTT Panel**, disponível para Android e iOS. Ele permite montar um painel personalizado com gráficos de linha, medidores e campos de texto, sem escrever nenhum código.

A imagem no topo deste README mostra um painel com três gráficos de linha: **Batimentos (BPM)**, **Respiração (RPM)** e **Distância do Radar**.

Como configurar:

1. Instale o **IoT MQTT Panel** na loja de aplicativos do seu celular.
2. Crie uma nova conexão informando o endereço IP do broker (o mesmo configurado no firmware), porta `1883` e deixe usuário e senha em branco, já que o broker não usa autenticação.
3. Adicione um painel do tipo **Line Graph** para cada informação e associe ao tópico correspondente:

| Painel | Tópico | Unidade sugerida |
|---|---|---|
| Batimentos | `MR60BHA1/batimentos` | BPM |
| Respiração | `MR60BHA1/respiracao` | RPM |
| Distância do Radar | `MR60BHA1/distancia` | m |

4. Os demais tópicos (`movimento`, `pos_x`, `pos_y`) também podem ser adicionados da mesma forma.

**Observações:**
- O celular precisa conseguir acessar o broker. Na mesma rede Wi-Fi isso funciona direto; fora de casa é necessário expor o broker ou usar uma VPN.
- O radar só envia batimentos e respiração com a pessoa parada e dentro da área de detecção, então os gráficos podem ficar estáveis ou sem novos valores quando não há leitura.

## Aplicativo Recomendado Android: RadarVital

O [RadarVital](https://github.com/kilherme/R60ABD1-MR60BHA1-MQTT) é um aplicativo Android, desenvolvido em Kotlin e Jetpack Compose, feito para este projeto. Ele recebe os dados do radar via MQTT, salva as leituras no próprio celular e mostra o monitoramento em tempo real e o histórico.

<p align="center">
  <img src="radarvital-ao-vivo.png" alt="Tela Ao Vivo do RadarVital" width="45%">
  <img src="radarvital-graficos.png" alt="Tela de gráficos do RadarVital" width="45%">
</p>

*À esquerda, a tela **Ao Vivo**; à direita, os **Gráficos** por intervalo de horário.*

Principais recursos:

- Visualização tipo radar com posição X/Y, rastro recente e status de presença.
- Batimentos, respiração, distância e movimentação em tempo real.
- Gráficos de até 12 horas, com histórico organizado por dia.
- Exportação diária em CSV.
- Conexão por TCP, TLS, WebSocket ou WSS, com usuário e senha opcionais.

Requer Android 7.0 ou superior. No app, abra a aba **MQTT** e informe o mesmo broker configurado no firmware (porta `1883` para TCP). As instruções de compilação estão no [repositório do aplicativo](https://github.com/kilherme/R60ABD1-MR60BHA1-MQTT).


## Script Linux: captura_mqtt.py e graficos_mqtt.py


Os scripts Python feito para este projeto são captura_mqtt.py e graficos_mqtt.py 
O script captura_mqtt.py recebe os dados do radar via MQTT, salva as leituras na pasta dados em formato CSV  enquanto o graficos_mqtt.py mostra o histórico salvo.
Ele abre o navegador com um gráfico por tópico numérico (batimentos, respiração, presença, distância, movimento, X e Y). Tópicos de texto como estado_movimento e o JSON ficam no CSV, mas não entram nos gráficos. O HTML carrega o plotly.js pela internet; se quiser um arquivo que abra offline, use --offline.

<p align="center">
  <img src="iot-mqtt-panel.jpg" alt="Captura pra uso em Debug" width="45%">
</p>

Para usar o script:

Opção 1: pip install paho-mqtt pandas plotly
Opção 2: pip3 install paho-mqtt pandas plotly
Opção 3: sudo apt install python-plotly

python graficos_mqtt.py --offline ou python3 graficos_mqtt.py --offline

- Batimentos, respiração, distância e movimentação em tempo real.
- Gráficos com possibilidade de zoom para qualquer trecho, gravados numa linha contínua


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
- IoT MQTT Panel (aplicativo para Android e iOS)
- [RadarVital – Aplicativo Android](https://github.com/kilherme/R60ABD1-MR60BHA1-MQTT)

## Autor

GitHub: https://github.com/kilherme

## Repositório

https://github.com/kilherme/MR60BHA1-R60ABD1-ESP32DEV-BOARD-MQTT
