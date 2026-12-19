#!/usr/bin/env python3
"""
Lê os CSVs gerados por captura_mqtt.py e cria um HTML interativo com um
gráfico por tópico numérico (zoom, arrastar, passar o mouse para ver valores).

Uso:
    python graficos_mqtt.py                         # todos os CSVs de ./dados
    python graficos_mqtt.py --pasta dados --dia 2026-12-18
    python graficos_mqtt.py --de "2026-12-18 13:00" --ate "2026-12-18 14:00"
    python graficos_mqtt.py --offline               # HTML sem depender de internet
"""
import argparse
import sys
import webbrowser
from pathlib import Path

import pandas as pd
import plotly.graph_objects as go
from plotly.subplots import make_subplots

# Ordem preferida dos gráficos e cores/títulos
ORDEM = ["batimentos", "respiracao", "presenca", "distancia", "movimento", "pos_x", "pos_y"]
TITULOS = {
    "batimentos": "Batimentos (BPM)",
    "respiracao": "Respiração (RPM)",
    "presenca": "Presença (0/1)",
    "distancia": "Distância (m)",
    "movimento": "Movimento",
    "pos_x": "Posição X (m)",
    "pos_y": "Posição Y (m)",
}


def main():
    ap = argparse.ArgumentParser(description="Gera gráficos a partir dos CSVs capturados")
    ap.add_argument("--pasta", default="dados", help="Pasta com os CSVs")
    ap.add_argument("--dia", help="Somente um dia (AAAA-MM-DD)")
    ap.add_argument("--de", help="Início do intervalo, ex.: '2026-12-18 13:00'")
    ap.add_argument("--ate", help="Fim do intervalo")
    ap.add_argument("--saida", default="graficos.html", help="Arquivo HTML de saída")
    ap.add_argument("--offline", action="store_true", help="Embute o plotly.js no HTML (~4 MB)")
    ap.add_argument("--nao-abrir", action="store_true", help="Não abrir o navegador")
    args = ap.parse_args()

    padrao = f"dados_{args.dia}.csv" if args.dia else "dados_*.csv"
    arquivos = sorted(Path(args.pasta).glob(padrao))
    if not arquivos:
        sys.exit(f"Nenhum CSV encontrado em '{args.pasta}' ({padrao}).")

    df = pd.concat((pd.read_csv(a, dtype=str) for a in arquivos), ignore_index=True)
    df["timestamp"] = pd.to_datetime(df["timestamp"], errors="coerce")
    df["valor"] = pd.to_numeric(df["valor"], errors="coerce")
    # Descarta linhas inválidas e tópicos não numéricos (ex.: JSON, "parado/movendo")
    df = df.dropna(subset=["timestamp", "valor"])

    if args.de:
        df = df[df["timestamp"] >= pd.to_datetime(args.de)]
    if args.ate:
        df = df[df["timestamp"] <= pd.to_datetime(args.ate)]
    if df.empty:
        sys.exit("Sem dados numéricos no período escolhido.")

    df["nome"] = df["topico"].str.split("/").str[-1]
    nomes = sorted(df["nome"].unique(), key=lambda n: (ORDEM.index(n) if n in ORDEM else 99, n))

    fig = make_subplots(
        rows=len(nomes), cols=1, shared_xaxes=True, vertical_spacing=0.04,
        subplot_titles=[TITULOS.get(n, n) for n in nomes],
    )
    for i, nome in enumerate(nomes, start=1):
        d = df[df["nome"] == nome].sort_values("timestamp")
        fig.add_trace(
            go.Scattergl(
                x=d["timestamp"], y=d["valor"], mode="lines", name=nome,
                line_shape="hv" if nome == "presenca" else "linear",
            ),
            row=i, col=1,
        )

    fig.update_layout(
        height=max(350, 260 * len(nomes)), showlegend=False,
        title=f"MR60BHA1 — {df['timestamp'].min():%d/%m/%Y %H:%M} a {df['timestamp'].max():%d/%m/%Y %H:%M}",
        hovermode="x unified", margin=dict(t=80, b=40),
    )

    saida = Path(args.saida)
    fig.write_html(saida, include_plotlyjs=True if args.offline else "cdn")
    print(f"{len(df)} pontos de {len(nomes)} tópicos ({len(arquivos)} arquivo(s)) -> {saida.resolve()}")
    if not args.nao_abrir:
        webbrowser.open(saida.resolve().as_uri())


if __name__ == "__main__":
    main()
