#!/usr/bin/env python3
# Gera o atlas.ppm de 8 x 8 células (128 x 128 px) a partir do atlas original de 4 x 4
# (tools/atlas/atlas-original-64.ppm): copia as 11 células antigas, sem alterar um pixel, para
# a posição nova (linha i//8, coluna i%8) e desenha as células novas (11 a 17) em pixel art.
# O resto fica preto (as células 18 a 24 são do WePinky; 25 a 27, as plantas da grama; 28 a 33, a fábrica e os gigantes). Determinístico: todo ruído usa random.Random com semente fixa.
# Roda da raiz do projeto:  python3 tools/atlas/gera-atlas.py
import random

T = 16                 # lado da célula em pixels
ANTIGO, NOVO = 4, 8    # células por lado
MAGENTA = (255, 0, 255)

def le_ppm(caminho):
    d = open(caminho, 'rb').read().split(b'\n', 3)
    l, a = map(int, d[1].split())
    return l, a, d[3]

def pega(img, lado, por_lado, i):
    r, c = divmod(i, por_lado)
    return [[tuple(img[((r*T+y)*lado + c*T+x)*3:][:3]) for x in range(T)] for y in range(T)]

def lim(v): return max(0, min(255, int(v)))
def tom(base, d): return tuple(lim(v + d) for v in base)

def vazia(cor): return [[cor] * T for _ in range(T)]

def diamante(pedra):
    g = [l[:] for l in pedra]                       # fundo = célula da pedra
    r = random.Random(11)
    for cx, cy in ((2, 2), (9, 3), (5, 7), (11, 10), (2, 11)):   # 5 grupinhos 2 x 2, sem sobreposição
        for dx, dy in ((0, 0), (1, 0), (0, 1), (1, 1)):
            if r.random() < 0.85:
                g[cy+dy][cx+dx] = r.choice(((72, 214, 214), (92, 224, 228), (60, 190, 204)))
        g[cy][cx] = (200, 255, 255)                 # brilho
    return g

def terracota():
    r = random.Random(12)
    return [[tom((158, 86, 58), r.randint(-7, 7)) for _ in range(T)] for _ in range(T)]

def obsidiana():
    r = random.Random(13)
    g = [[tom((22, 12, 36), r.randint(-4, 6)) for _ in range(T)] for _ in range(T)]
    for _ in range(7):                              # manchas e veios roxos mais claros
        x, y = r.randrange(T), r.randrange(T)
        for _ in range(r.randint(2, 4)):
            g[y][x] = tom((70, 36, 110), r.randint(-10, 14))
            x = (x + r.choice((-1, 0, 1))) % T
            y = (y + r.choice((0, 1))) % T
    return g

def chapeu():
    r = random.Random(14)
    g = [[tom((176, 36, 32), r.randint(-8, 8)) for _ in range(T)] for _ in range(T)]
    for x0, y0, t in ((2, 2, 3), (9, 1, 2), (12, 7, 3), (4, 8, 2), (8, 12, 3), (1, 13, 2)):
        for y in range(y0, min(T, y0+t)):
            for x in range(x0, min(T, x0+t)):
                g[y][x] = (240, 232, 210) if (x + y) % 5 else (228, 214, 186)
    return g

def caule():
    r = random.Random(15)
    fibra = [r.randint(-18, -6) if r.random() < 0.4 else r.randint(-3, 3) for _ in range(T)]
    return [[tom((222, 206, 168), fibra[x] + r.randint(-3, 3)) for x in range(T)] for y in range(T)]

def cerca():
    # Madeira cheia (sem magenta): o formato da cerca vem da geometria, não da
    # textura. Tábuas horizontais de 4 px, com a emenda mais escura.
    r = random.Random(16)
    g = vazia((150, 116, 68))
    for y in range(T):
        for x in range(T):
            d = -34 if y % 4 == 3 else r.randint(-14, 12)   # emenda entre tábuas
            g[y][x] = tom((150, 116, 68), d)                # mais clara que o tronco
    return g

def tocha():
    # Só as colunas 7 e 8 e as linhas 6 a 15 chegam à tela (o palito é 2/16 x 10/16
    # e a geometria recorta o resto); o magenta em volta fica de enfeite. As
    # colunas 6 e 9 e a linha 5 repetem as cores do palito, para o filtro da
    # textura não misturar magenta na borda dele.
    # Linhas 6 a 9: chama (amarelo no miolo, laranja nas pontas); 10 a 15: cabo.
    g = vazia((255, 0, 255))
    r = random.Random(17)
    chama = {6: ((255, 150, 30), (255, 150, 30)), 7: ((255, 214, 60), (255, 190, 50)),
             8: ((255, 236, 110), (255, 214, 60)), 9: ((255, 190, 50), (230, 120, 20))}
    for y, (a, b) in chama.items():
        g[y][7] = a; g[y][8] = b
    for y in range(10, 16):
        g[y][7] = tom((126, 90, 46), r.randint(-8, 6))
        g[y][8] = tom((98, 68, 34), r.randint(-8, 6))      # lado de sombra, mais escuro
    for y in range(6, 16):
        g[y][6] = g[y][7]; g[y][9] = g[y][8]                # folga dos lados
    for x in range(6, 10):
        g[5][x] = g[6][x]                                   # folga de cima
    return g

ROSA = (238, 132, 178)

def grama_rosa_topo():
    # Rosa-chiclete, com manchas mais claras e mais escuras.
    r = random.Random(18)
    g = [[tom(ROSA, r.randint(-9, 9)) for _ in range(T)] for _ in range(T)]
    for _ in range(9):
        x, y = r.randrange(T), r.randrange(T)
        d = r.choice((-20, 22))
        for dx, dy in ((0, 0), (1, 0), (0, 1)):
            g[(y+dy) % T][(x+dx) % T] = tom(ROSA, d + r.randint(-4, 4))
    return g

def grama_rosa_lado(terra, topo):
    # Terra da célula 2 com uma faixa de 3 px da grama rosa no alto e uma
    # quarta linha irregular, como a célula 1 faz com a grama comum.
    r = random.Random(19)
    g = [l[:] for l in terra]
    for x in range(T):
        for y in range(3):
            g[y][x] = topo[y][x]
        if r.random() < 0.5:
            g[3][x] = topo[3][x]
    return g

def folha_rosa():
    # Flor de cerejeira: rosa-clara com vazados em magenta, que o teste de alfa recorta.
    r = random.Random(20)
    g = [[tom((250, 172, 206), r.randint(-22, 6)) for _ in range(T)] for _ in range(T)]
    for _ in range(26):
        g[r.randrange(T)][r.randrange(T)] = (216, 92, 146)
    for _ in range(34):
        g[r.randrange(T)][r.randrange(T)] = MAGENTA
    return g

def areia_rosa():
    # Pó compacto: rosa muito claro, com pontos de brilho.
    r = random.Random(21)
    g = [[tom((246, 206, 220), r.randint(-7, 5)) for _ in range(T)] for _ in range(T)]
    for _ in range(9):
        g[r.randrange(T)][r.randrange(T)] = (255, 246, 226)
    return g

def petalas():
    # Pétalas soltas boiando; o resto é magenta (o teste de alfa recorta).
    r = random.Random(22)
    g = [[MAGENTA] * T for _ in range(T)]
    for cx, cy, rx, ry in ((4, 4, 2.6, 1.8), (11, 3, 1.8, 2.5), (8, 8, 2.7, 2.0), (3, 11, 1.8, 2.5), (12, 12, 2.6, 1.9)):
        for y in range(T):
            for x in range(T):
                if ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1.0:
                    g[y][x] = tom((255, 158, 196) if (x + y) % 4 else (240, 112, 164), r.randint(-6, 6))
    return g

def fita():
    # Quatro fitas de cetim pendentes, de 2 px, com um lado na sombra. Toda
    # fita encosta no alto (a célula de cima continua).
    r = random.Random(23)
    g = [[MAGENTA] * T for _ in range(T)]
    for x0, cor in ((1, (236, 70, 136)), (5, (255, 190, 214)), (9, (236, 70, 136)), (13, (255, 214, 130))):
        fim = 11 + r.randint(0, 5)
        for y in range(min(T, fim)):
            x = x0 + ((y // 4) % 2)
            g[y][x] = tom(cor, r.randint(-5, 5))
            g[y][min(T - 1, x + 1)] = tom(cor, -34 + r.randint(-5, 5))
    return g

def pincel():
    # Pincel de maquiagem espetado no chão: cabo rosa, virola dourada e cerdas.
    r = random.Random(24)
    g = [[MAGENTA] * T for _ in range(T)]
    for y in range(9, T):
        g[y][7] = tom((240, 96, 156), r.randint(-6, 6))
        g[y][8] = tom((196, 60, 118), r.randint(-6, 6))
    for y in (7, 8):
        for x in range(6, 10):
            g[y][x] = tom((236, 190, 84), (9 - x) * 8 - 12)
    for y in range(0, 7):
        meia = (2, 3, 4, 4, 4, 3, 2)[y]
        for x in range(8 - meia, 8 + meia):
            g[y][x] = tom((126, 72, 60) if y > 2 else (250, 176, 204), r.randint(-12, 12))
    return g

def plastico():
    # Plástico rosa liso: uma placa por bloco, com emenda discreta e um reflexo no canto.
    r = random.Random(28)
    g = [[tom((243, 112, 172), r.randint(-4, 4)) for _ in range(T)] for _ in range(T)]
    for i in range(T):
        g[15][i] = tom((222, 88, 150), r.randint(-4, 4))
        g[i][15] = tom((222, 88, 150), r.randint(-4, 4))
    for x, y in ((2, 2), (3, 2), (2, 3)):
        g[y][x] = (255, 168, 208)
    return g

def dourado():
    # Metal dourado escovado na horizontal, claro no alto e escuro no pé.
    r = random.Random(29)
    return [[tom((232, 184, 76), 26 - 3 * y + r.randint(-9, 9)) for x in range(T)] for y in range(T)]

def bastao():
    # Cera de batom: vermelho liso com um brilho vertical.
    r = random.Random(30)
    return [[tom((216, 24, 62), (46 if x in (4, 5) else 0) - (18 if x > 11 else 0) + r.randint(-5, 5))
             for x in range(T)] for y in range(T)]

def moedor_lado():
    # Aço com parafusos nos cantos e a faixa de perigo, amarela e preta, no meio.
    r = random.Random(31)
    g = [[tom((120, 124, 134), r.randint(-7, 7)) for _ in range(T)] for _ in range(T)]
    for y in range(6, 11):
        for x in range(T):
            g[y][x] = (240, 196, 40) if ((x + y) // 3) % 2 else (34, 30, 34)
    for x, y in ((1, 1), (14, 1), (1, 14), (14, 14)):
        g[y][x] = (60, 62, 70)
    return g

def moedor_topo():
    # A boca: moldura de aço e o fundo escuro, manchado de rosa.
    r = random.Random(32)
    g = [[tom((24, 18, 24), r.randint(-6, 6)) for _ in range(T)] for _ in range(T)]
    for y in range(T):
        for x in range(T):
            if x < 1 or y < 1 or x > 14 or y > 14:
                g[y][x] = tom((120, 124, 134), r.randint(-7, 7))
            elif r.random() < 0.10:
                g[y][x] = (226, 84, 150)
    return g

def esteira():
    # Borracha escura com ripas.
    r = random.Random(33)
    return [[tom((70, 66, 76) if x % 4 else (44, 40, 50), r.randint(-5, 5)) for x in range(T)] for y in range(T)]

def papoula():
    # Haste fina com duas folhas e a flor vermelha de miolo escuro no alto.
    r = random.Random(25)
    g = [[MAGENTA] * T for _ in range(T)]
    for y in range(7, T):
        g[y][7] = tom((58, 112, 42), r.randint(-8, 8))
    for x, y in ((6, 12), (5, 11), (8, 13), (9, 12), (10, 11)):
        g[y][x] = tom((74, 134, 52), r.randint(-8, 8))
    for y in range(2, 8):                                   # pétalas: 6 x 6 sem os cantos
        for x in range(5, 11):
            if (x in (5, 10)) and (y in (2, 7)): continue
            g[y][x] = tom((204, 36, 30), r.randint(-16, 16))
    for x, y in ((7, 4), (8, 4), (7, 5), (8, 5)):
        g[y][x] = (44, 22, 26)
    return g

def margarida():
    # Duas flores de pétalas brancas e miolo amarelo, em alturas diferentes.
    r = random.Random(26)
    g = [[MAGENTA] * T for _ in range(T)]
    for cx, cy in ((5, 4), (11, 7)):
        for y in range(cy, T):
            g[y][cx] = tom((66, 122, 46), r.randint(-8, 8))
        for dx in range(-2, 3):
            for dy in range(-2, 3):
                if abs(dx) == 2 and abs(dy) == 2: continue
                g[cy + dy][cx + dx] = tom((236, 238, 232), r.randint(-12, 8))
        for dx, dy in ((0, 0), (1, 0), (0, 1), (-1, 0), (0, -1)):
            g[cy + dy][cx + dx] = tom((240, 196, 40), r.randint(-10, 10))
    for x, y in ((6, 12), (7, 11), (10, 13), (9, 12)):
        g[y][x] = tom((78, 138, 54), r.randint(-8, 8))
    return g

def capim():
    # Lâminas de altura variada, mais escuras no pé, que se abrem para as pontas.
    r = random.Random(27)
    g = [[MAGENTA] * T for _ in range(T)]
    for x0, alto, abre in ((1, 8, -1), (3, 12, 0), (5, 10, -1), (7, 14, 0), (8, 11, 1),
                           (10, 13, 1), (12, 9, 0), (14, 11, 1)):
        for k in range(alto):
            x = x0 + (abre if k > alto * 0.6 else 0)
            if 0 <= x < T:
                g[T - 1 - k][x] = tom((62, 116, 40), 3 * k + r.randint(-8, 8))
    return g

def main():
    l, a, orig = le_ppm('tools/atlas/atlas-original-64.ppm')
    assert (l, a) == (64, 64)
    L = NOVO * T
    img = bytearray(L * L * 3)                              # tudo preto
    def poe(i, cel):
        r, c = divmod(i, NOVO)
        for y in range(T):
            for x in range(T):
                o = ((r*T+y)*L + c*T+x)*3
                img[o:o+3] = bytes(cel[y][x])
    for i in range(11):
        poe(i, pega(orig, 64, ANTIGO, i))
    pedra = pega(orig, 64, ANTIGO, 3)
    for i, cel in enumerate((diamante(pedra), terracota(), obsidiana(), chapeu(), caule(), cerca(), tocha()), 11):
        poe(i, cel)
    topo = grama_rosa_topo()
    for i, cel in enumerate((topo, grama_rosa_lado(pega(orig, 64, ANTIGO, 2), topo),
                             folha_rosa(), areia_rosa(), petalas(), fita(), pincel(),
                             papoula(), margarida(), capim(),
                             plastico(), dourado(), bastao(), moedor_lado(), moedor_topo(), esteira()), 18):
        poe(i, cel)
    with open('atlas.ppm', 'wb') as f:
        f.write(b'P6\n%d %d\n255\n' % (L, L))
        f.write(img)

main()
