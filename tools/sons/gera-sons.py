#!/usr/bin/env python3
"""Gera os sons do explosivo, do arqueiro, do WePinky, das ferramentas e do objetivo em sons/ (WAV mono, 44,1 kHz, 16 bits).

Sons sintetizados por código, sem terceiros: nada de direitos a listar no README.
Cada arquivo tem semente fixa, então rodar duas vezes dá arquivos idênticos.

    python3 tools/sons/gera-sons.py          # da raiz do projeto

Arquivos: explosao(.wav,_2,_3), pavio, arco(.wav,_2,_3), flecha_crava(.wav,_2,_3),
wepinky (laço de 8 s), moedor, perfuminho, batom_bote(.wav,_2), batom_golpe(.wav,_2),
queda, mergulho, vitoria, tiro(.wav,_2,_3), recarga, picareta(.wav,_2,_3).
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


def wepinky():
    """Laço de 8 s: caixinha de música em escala pentatônica, com brilhos. A cauda de cada nota
    passa do fim e volta ao começo (índice módulo n), então a emenda não se ouve."""
    rng = random.Random(1501)
    n = int(TAXA * 8.0)
    saida = [0.0] * n
    do = 523.25
    grau = {0: 1.0, 1: 9 / 8, 2: 5 / 4, 3: 3 / 2, 4: 5 / 3, 5: 2.0, 6: 9 / 4, 7: 5 / 2}
    melodia = (2, 3, 5, 3, 4, 3, 2, 0, 1, 2, 4, 2, 3, None, 5, None)     # uma nota a cada 0,5 s
    notas = [(0.5 * i, do * grau[g], 0.5) for i, g in enumerate(melodia) if g is not None]
    notas += [(2.0 * i, do / 2 * grau[g], 0.4) for i, g in enumerate((0, 4, 1, 3))]
    notas += [(rng.uniform(0.0, 8.0), do * 4 * grau[rng.randrange(5)], 0.06) for _ in range(14)]
    for inicio, freq, vol in notas:
        for k in range(int(TAXA * 1.6)):
            t = k / TAXA
            env = min(1.0, t / 0.004) * math.exp(-t * 3.6)
            saida[(int(TAXA * inicio) + k) % n] += vol * env * (
                math.sin(2 * math.pi * freq * t) + 0.35 * math.exp(-t * 9.0) * math.sin(2 * math.pi * 4.0 * freq * t))
    return normaliza(saida, -3.0)


def moedor(semente):
    """Vidro triturado: estalos agudos sobre um ronco de motor, e um tilintar no fim."""
    rng = random.Random(semente)
    n = int(TAXA * 1.1)
    baixo = passa_baixa(ruido(rng, n), 0.05)
    saida = []
    for i in range(n):
        t = i / TAXA
        env = min(1.0, t / 0.03) * math.exp(-max(0.0, t - 0.5) * 8.0)
        dentes = 0.5 + 0.5 * math.sin(2 * math.pi * 22.0 * t)
        saida.append(env * (2.0 * baixo[i] * dentes + 0.3 * math.sin(2 * math.pi * 70.0 * t)))
    for _ in range(26):
        inicio, freq, vol = rng.uniform(0.03, 0.75), rng.uniform(2200.0, 6000.0), rng.uniform(0.15, 0.45)
        for k in range(int(TAXA * 0.12)):
            t = k / TAXA
            saida[int(TAXA * inicio) + k] += vol * math.exp(-t * 55.0) * math.sin(2 * math.pi * freq * t)
    return normaliza(saida, -4.0)


def perfuminho():
    """Gritinho contente: três piados que sobem de tom, com vibrato."""
    n = int(TAXA * 0.75)
    saida = [0.0] * n
    for inicio, f0, f1, dur in ((0.0, 700.0, 1000.0, 0.12), (0.16, 850.0, 1250.0, 0.12), (0.32, 1000.0, 1700.0, 0.34)):
        fase, m = 0.0, int(TAXA * dur)
        for k in range(m):
            u = k / m
            f = f0 + (f1 - f0) * u + 35.0 * math.sin(2 * math.pi * 14.0 * k / TAXA)
            fase += 2 * math.pi * f / TAXA
            saida[int(TAXA * inicio) + k] += math.sin(math.pi * u) ** 0.6 * (math.sin(fase) + 0.25 * math.sin(2 * fase))
    return normaliza(saida, -5.0)


def batom_bote(semente, coef, atraso):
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


def batom_golpe(semente, coef):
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


def queda(semente):
    """Baque da queda: um grave que desce de 120 a 45 Hz com ruído abafado no impacto."""
    rng = random.Random(semente)
    n = int(TAXA * 0.35)
    base = passa_baixa(ruido(rng, n), 0.12)
    saida, fase = [], 0.0
    for i in range(n):
        t = i / TAXA
        fase += 2 * math.pi * (45.0 + 75.0 * math.exp(-t * 18.0)) / TAXA
        saida.append(0.9 * math.sin(fase) * math.exp(-t * 14.0) + 1.6 * base[i] * math.exp(-t * 28.0))
    return normaliza(saida)


def mergulho(semente):
    """Entrar debaixo d'água: ruído grave que some e bolhas (apitos curtos que sobem de tom)."""
    rng = random.Random(semente)
    n = int(TAXA * 0.9)
    base = passa_baixa(passa_baixa(ruido(rng, n), 0.06), 0.06)
    saida = [5.0 * a * min(1.0, i / (TAXA * 0.03)) * math.exp(-(i / TAXA) * 5.0) for i, a in enumerate(base)]
    for k in range(7):
        inicio, freq, tam = 0.12 + 0.10 * k + rng.uniform(0, 0.04), rng.uniform(260.0, 520.0), 0.07
        m, fase = int(TAXA * tam), 0.0
        for j in range(m):
            fase += 2 * math.pi * freq * (1.0 + 0.9 * j / m) / TAXA
            p = int(TAXA * inicio) + j
            if p < n:
                saida[p] += 0.35 * math.sin(fase) * math.sin(math.pi * j / m) ** 2
    return normaliza(saida, -3.0)


def vitoria():
    """Fanfarra: arpejo de dó maior (dó, mi, sol) e o dó de cima sustentado com o acorde."""
    n = int(TAXA * 1.9)
    saida = [0.0] * n
    notas = [(0.00, 523.25, 0.30, 1.0), (0.15, 659.25, 0.30, 1.0), (0.30, 783.99, 0.30, 1.0),
             (0.45, 1046.50, 1.40, 1.0), (0.45, 783.99, 1.40, 0.5), (0.45, 659.25, 1.40, 0.5)]
    for inicio, freq, tam, vol in notas:
        m = int(TAXA * tam)
        for k in range(m):
            t = k / TAXA
            env = min(1.0, t / 0.01) * math.exp(-t * 3.0) * min(1.0, (m - k) / (TAXA * 0.03))
            onda = sum(math.sin(2 * math.pi * freq * h * t) / h for h in (1, 2, 3, 4))
            saida[int(TAXA * inicio) + k] += vol * env * onda
    return normaliza(saida, -3.0)


def tiro(semente, coef):
    """Disparo: estalo agudo de poucos ms, um corpo grave que desce de tom e a cauda abafada."""
    rng = random.Random(semente)
    n = int(TAXA * 0.45)
    r = ruido(rng, n)
    cauda = passa_baixa(r, coef)
    saida, fase = [], 0.0
    for i in range(n):
        t = i / TAXA
        fase += 2 * math.pi * (60.0 + 190.0 * math.exp(-t * 45.0)) / TAXA
        saida.append(r[i] * math.exp(-t * 130.0) + 0.9 * math.sin(fase) * math.exp(-t * 26.0)
                     + 1.3 * cauda[i] * math.exp(-t * 13.0))
    return normaliza(saida, -3.0)


def recarga(semente):
    """Troca do pente: três cliques de metal (sai, entra, ferrolho), o último mais forte."""
    rng = random.Random(semente)
    n = int(TAXA * 1.3)
    saida = [0.0] * n
    for inicio, freq, vol in ((0.10, 1500.0, 0.5), (0.75, 1150.0, 0.7), (1.02, 1900.0, 0.8), (1.10, 1300.0, 1.0)):
        for k in range(int(TAXA * 0.07)):
            t = k / TAXA
            saida[int(TAXA * inicio) + k] += vol * math.exp(-t * 75.0) * (
                rng.uniform(-1.0, 1.0) * 0.8 + 0.5 * math.sin(2 * math.pi * freq * t))
    return normaliza(saida, -6.0)


def picareta(semente, freq):
    """Metal na pedra: três parciais que não são harmônicos e um estalo no começo."""
    rng = random.Random(semente)
    n = int(TAXA * 0.16)
    saida = []
    for i in range(n):
        t = i / TAXA
        metal = sum(math.sin(2 * math.pi * freq * k * t) * math.exp(-t * d) * v
                    for k, d, v in ((1.0, 34.0, 1.0), (2.76, 48.0, 0.6), (5.40, 70.0, 0.3)))
        saida.append((0.6 * metal + rng.uniform(-1.0, 1.0) * math.exp(-t * 160.0)) * min(1.0, t / 0.001))
    return normaliza(saida, -5.0)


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
    grava("wepinky.wav",          wepinky())
    grava("moedor.wav",           moedor(1551))
    grava("perfuminho.wav",       perfuminho())
    grava("batom_bote.wav",      batom_bote(1601, 0.20, 0.18))
    grava("batom_bote_2.wav",    batom_bote(1602, 0.28, 0.24))
    grava("batom_golpe.wav",   batom_golpe(1701, 0.40))
    grava("batom_golpe_2.wav", batom_golpe(1702, 0.30))
    grava("queda.wav",      queda(1801))
    grava("mergulho.wav",   mergulho(1901))
    grava("vitoria.wav",    vitoria())
    grava("tiro.wav",       tiro(2001, 0.10))
    grava("tiro_2.wav",     tiro(2002, 0.08))
    grava("tiro_3.wav",     tiro(2003, 0.12))
    grava("recarga.wav",    recarga(2051))
    grava("picareta.wav",   picareta(2101, 920.0))
    grava("picareta_2.wav", picareta(2102, 860.0))
    grava("picareta_3.wav", picareta(2103, 990.0))


if __name__ == "__main__":
    main()
