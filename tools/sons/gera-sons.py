#!/usr/bin/env python3
"""Gera os sons do explosivo, do arqueiro e do pântano em sons/ (WAV mono, 44,1 kHz, 16 bits).

Sons sintetizados por código, sem terceiros: nada de direitos a listar no README.
Cada arquivo tem semente fixa, então rodar duas vezes dá arquivos idênticos.

    python3 tools/sons/gera-sons.py          # da raiz do projeto

Arquivos: explosao(.wav,_2,_3), pavio, arco(.wav,_2,_3), flecha_crava(.wav,_2,_3),
pantano (laço de 8 s), jacare_bote(.wav,_2), jacare_mordida(.wav,_2).
"""
import math
import os
import random
import struct
import wave

TAXA = 44100
PASTA = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "sons")


def normaliza(amostras, pico_db=-1.0):
    """Escala para o pico ficar em pico_db dBFS."""
    pico = max(abs(a) for a in amostras) or 1.0
    ganho = (10 ** (pico_db / 20.0)) / pico
    return [a * ganho for a in amostras]


def grava(nome, amostras):
    caminho = os.path.join(PASTA, nome)
    with wave.open(caminho, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(TAXA)
        w.writeframes(b"".join(struct.pack("<h", int(round(max(-1.0, min(1.0, a)) * 32767)))
                               for a in amostras))


def passa_baixa(x, coef):
    """Um polo: y[n] = y[n-1] + coef * (x[n] - y[n-1]); coef menor = mais grave."""
    y, saida = 0.0, []
    for a in x:
        y += coef * (a - y)
        saida.append(y)
    return saida


def passa_alta(x, coef):
    """O que sobra depois de tirar o passa-baixa: só os agudos."""
    baixo = passa_baixa(x, coef)
    return [a - b for a, b in zip(x, baixo)]


def ruido(rng, n):
    return [rng.uniform(-1.0, 1.0) for _ in range(n)]


def explosao(semente, coef):
    rng = random.Random(semente)
    n = int(TAXA * 1.2 * 1.5)                      # cauda até ~1,8 s
    base = passa_baixa(ruido(rng, n), coef)
    ataque = int(TAXA * 0.005)                     # 5 ms
    saida = []
    for i, a in enumerate(base):
        t = i / TAXA
        env = math.exp(-t / (1.2 / 4.0))           # cai ~35 dB em 1,2 s
        if i < ataque:
            env *= i / ataque
        saida.append(a * env)
    # corta onde a cauda já é inaudível: duração total ~1,2 s
    return normaliza(saida[: int(TAXA * 1.2)])


def pavio(semente):
    rng = random.Random(semente)
    n = int(TAXA * 1.5)
    base = passa_alta(ruido(rng, n), 0.25)
    saida = []
    for i, a in enumerate(base):
        t = i / TAXA
        trem = 0.8 + 0.2 * math.sin(2 * math.pi * 14.0 * t)        # tremolo leve
        borda = min(1.0, t / 0.03, (n / TAXA - t) / 0.05)          # entra e sai sem estalo
        saida.append(a * trem * borda)
    return normaliza(saida)


def arco(semente, freq, decai):
    rng = random.Random(semente)
    n = int(TAXA * 0.15)
    saida = []
    for i in range(n):
        t = i / TAXA
        corda = math.sin(2 * math.pi * freq * t) * math.exp(-t * decai)
        clique = rng.uniform(-1.0, 1.0) * math.exp(-t * 400.0)
        saida.append(0.8 * corda + 0.6 * clique)
    return normaliza(saida)


def flecha_crava(semente, coef):
    rng = random.Random(semente)
    n = int(TAXA * 0.08)
    base = passa_baixa(ruido(rng, n), coef)
    saida = [a * math.exp(-(i / TAXA) * 55.0) for i, a in enumerate(base)]
    return normaliza(saida)


def passa_baixa_circular(x, coef):
    """Passa-baixa que dá a volta: filtra duas voltas e fica com a segunda, então o fim
    emenda no começo sem estalo (o laço do pântano precisa disso)."""
    return passa_baixa(x + x, coef)[len(x):]


def pantano(semente):
    """Laço de 8 s: coaxar grave espaçado + chiado de insetos filtrado. Tudo periódico em 8 s."""
    rng = random.Random(semente)
    duracao = 8.0
    n = int(TAXA * duracao)
    # insetos: ruído só de agudos (passa-alta circular), com o volume balançando em ciclos
    # que cabem um número inteiro de vezes em 8 s
    r = ruido(rng, n)
    chiado = [a - b for a, b in zip(r, passa_baixa_circular(r, 0.30))]
    saida = []
    for i in range(n):
        t = i / TAXA
        vai = 0.55 + 0.25 * math.sin(2 * math.pi * 3.0 * t / duracao) \
            + 0.20 * math.sin(2 * math.pi * 11.0 * t / duracao + 1.3)
        saida.append(0.10 * chiado[i] * vai)
    # coaxar: pulsos graves de ~100 Hz com tremolo rápido, espaçados; a cauda passa do fim
    # e volta ao começo (índice módulo n)
    for inicio, freq, tam in ((0.7, 95.0, 0.38), (1.6, 110.0, 0.30), (3.9, 88.0, 0.45),
                              (4.8, 102.0, 0.32), (6.3, 92.0, 0.40), (7.3, 118.0, 0.26)):
        m = int(TAXA * tam)
        for k in range(m):
            u = k / TAXA
            env = math.sin(math.pi * k / m) ** 2
            tremolo = 0.6 + 0.4 * math.sin(2 * math.pi * 38.0 * u)
            onda = math.sin(2 * math.pi * freq * u) + 0.5 * math.sin(2 * math.pi * 2.0 * freq * u)
            saida[(int(TAXA * inicio) + k) % n] += 0.35 * onda * env * tremolo
    return normaliza(saida)


def jacare_bote(semente, coef, atraso):
    """Sibilo de ruído filtrado que sobe e cai, com um respingo (ruído agudo curto) no meio."""
    rng = random.Random(semente)
    n = int(TAXA * 0.7)
    sibilo = passa_alta(ruido(rng, n), coef)
    respingo = passa_alta(ruido(rng, n), 0.5)
    saida = []
    for i in range(n):
        t = i / TAXA
        env = min(1.0, t / 0.08) * math.exp(-t * 4.0)
        gota = math.exp(-max(0.0, t - atraso) * 30.0) if t >= atraso else 0.0
        saida.append(0.7 * sibilo[i] * env + 0.8 * respingo[i] * gota)
    return normaliza(saida)


def jacare_mordida(semente, coef):
    """Estalo seco curto: ruído passa-baixa com queda muito rápida e um clique no começo."""
    rng = random.Random(semente)
    n = int(TAXA * 0.12)
    base = passa_baixa(ruido(rng, n), coef)
    saida = []
    for i in range(n):
        t = i / TAXA
        clique = rng.uniform(-1.0, 1.0) * math.exp(-t * 900.0)
        saida.append(base[i] * math.exp(-t * 45.0) + 0.9 * clique)
    return normaliza(saida)


def main():
    os.makedirs(PASTA, exist_ok=True)
    grava("explosao.wav",   explosao(1101, 0.10))
    grava("explosao_2.wav", explosao(1102, 0.07))
    grava("explosao_3.wav", explosao(1103, 0.13))
    grava("pavio.wav",      pavio(1201))
    grava("arco.wav",       arco(1301, 180.0, 40.0))
    grava("arco_2.wav",     arco(1302, 165.0, 45.0))
    grava("arco_3.wav",     arco(1303, 195.0, 35.0))
    grava("flecha_crava.wav",   flecha_crava(1401, 0.35))
    grava("flecha_crava_2.wav", flecha_crava(1402, 0.25))
    grava("flecha_crava_3.wav", flecha_crava(1403, 0.45))
    grava("pantano.wav",          pantano(1501))
    grava("jacare_bote.wav",      jacare_bote(1601, 0.20, 0.18))
    grava("jacare_bote_2.wav",    jacare_bote(1602, 0.28, 0.24))
    grava("jacare_mordida.wav",   jacare_mordida(1701, 0.40))
    grava("jacare_mordida_2.wav", jacare_mordida(1702, 0.30))


if __name__ == "__main__":
    main()
