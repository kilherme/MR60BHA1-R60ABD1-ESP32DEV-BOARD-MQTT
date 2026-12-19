#!/usr/bin/env python3
"""
Captura os dados do radar MR60BHA1 publicados no broker MQTT (Mosquitto)
e salva em arquivos CSV, um por dia: dados/dados_AAAA-MM-DD.csv

Colunas: timestamp, topico, valor

Uso:
    python captura_mqtt.py
    python captura_mqtt.py --host 192.168.1.15 --topico "MR60BHA1/#" --pasta dados

Para visualizar depois: python graficos_mqtt.py
"""
import argparse
import csv
from datetime import datetime
from pathlib import Path

import paho.mqtt.client as mqtt


def main():
    ap = argparse.ArgumentParser(description="Captura tópicos MQTT para CSV")
    ap.add_argument("--host", default="192.168.1.15", help="IP/host do broker")
    ap.add_argument("--port", type=int, default=1883, help="Porta do broker")
    ap.add_argument("--topico", default="MR60BHA1/#", help="Tópico (aceita # e +)")
    ap.add_argument("--pasta", default="dados", help="Pasta onde salvar os CSVs")
    args = ap.parse_args()

    pasta = Path(args.pasta)
    pasta.mkdir(parents=True, exist_ok=True)

    estado = {"dia": None, "arq": None, "csv": None, "linhas": 0}

    def abrir_arquivo(dia):
        """Abre (ou troca para) o CSV do dia, escrevendo o cabeçalho se novo."""
        if estado["arq"]:
            estado["arq"].close()
        caminho = pasta / f"dados_{dia}.csv"
        novo = not caminho.exists() or caminho.stat().st_size == 0
        estado["arq"] = open(caminho, "a", newline="", encoding="utf-8")
        estado["csv"] = csv.writer(estado["arq"])
        estado["dia"] = dia
        if novo:
            estado["csv"].writerow(["timestamp", "topico", "valor"])
        print(f"Gravando em {caminho}")

    def on_connect(client, userdata, flags, rc, *extra):
        if rc == 0:
            print(f"Conectado a {args.host}:{args.port}")
            client.subscribe(args.topico)
            print(f"Assinando {args.topico}")
        else:
            print(f"Falha ao conectar (código {rc})")

    def on_disconnect(client, userdata, *extra):
        print("Desconectado do broker, tentando reconectar...")

    def on_message(client, userdata, msg):
        # Ignora mensagens retidas: são valores antigos entregues ao assinar
        if msg.retain:
            return
        agora = datetime.now()
        dia = agora.strftime("%Y-%m-%d")
        if dia != estado["dia"]:
            abrir_arquivo(dia)
        valor = msg.payload.decode("utf-8", errors="replace")
        ts = agora.isoformat(sep=" ", timespec="milliseconds")
        estado["csv"].writerow([ts, msg.topic, valor])
        estado["arq"].flush()
        estado["linhas"] += 1
        print(f"{ts}  {msg.topic} = {valor}")

    # Compatível com paho-mqtt 2.x e 1.x
    try:
        client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)
    except AttributeError:
        client = mqtt.Client()

    client.on_connect = on_connect
    client.on_disconnect = on_disconnect
    client.on_message = on_message
    client.reconnect_delay_set(min_delay=1, max_delay=30)

    print(f"Conectando a {args.host}:{args.port} ... (Ctrl+C para parar)")
    try:
        client.connect(args.host, args.port, keepalive=60)
        client.loop_forever(retry_first_connection=True)
    except KeyboardInterrupt:
        print(f"\nEncerrado. {estado['linhas']} mensagens gravadas.")
    finally:
        client.disconnect()
        if estado["arq"]:
            estado["arq"].close()


if __name__ == "__main__":
    main()
