#!/usr/bin/env python3
# Confere o atlas.ppm gerado por gera-atlas.py. Roda da raiz: python3 tools/atlas/testa-atlas.py
import subprocess, sys

def le(caminho):
    d = open(caminho, 'rb').read()
    partes = d.split(b'\n', 3)
    assert partes[0] == b'P6', 'nao e P6'
    assert not partes[1].startswith(b'#'), 'comentario no cabecalho'
    l, a = map(int, partes[1].split())
    assert partes[2] == b'255', 'maximo diferente de 255'
    return l, a, partes[3]

def cel(img, lado, i, por_lado):
    r, c = divmod(i, por_lado)
    return [tuple(img[((r*16+y)*lado + c*16+x)*3:][:3]) for y in range(16) for x in range(16)]

falhas = 0
def ok(cond, msg):
    global falhas
    print(('ok    ' if cond else 'FALHA ') + msg)
    if not cond: falhas += 1

try:
    l, a, img = le('atlas.ppm')
except AssertionError as e:
    print('FALHA cabecalho:', e); sys.exit(1)
ok((l, a) == (128, 128) and len(img) == 128*128*3, 'atlas.ppm P6 128 x 128')
if (l, a) != (128, 128): sys.exit(1)
lo, ao, orig = le('tools/atlas/atlas-original-64.ppm')
ok((lo, ao) == (64, 64), 'original 64 x 64')
ok(all(cel(orig, 64, i, 4) == cel(img, 128, i, 8) for i in range(11)), 'celulas 0..10 identicas ao original')
M = (255, 0, 255)
for i in range(11, 17):
    c = cel(img, 128, i, 8)
    ok(M not in c and len(set(c)) > 1, 'celula %d sem magenta e nao uniforme' % i)
t = cel(img, 128, 17, 8)
ok(M in t and len(set(t)) > 2, 'celula 17 (tocha) nao e toda magenta')
ok(all(t[y*16+x] != M for y in range(5, 16) for x in range(6, 10)), 'celula 17: palito sem magenta encostado (colunas 6 a 9, linhas 5 a 15)')
# atlas-referencia-17.ppm esta CONGELADA: guarda as celulas 0 a 17 como foram entregues antes
# do wepinky e nunca deve ser regerada (regerar a partir do atlas atual faria o teste confirmar
# qualquer mudanca nelas). Quem muda as celulas 0 a 17 de proposito muda aqui a decisao, nao o arquivo.
lr, ar, ref = le('tools/atlas/atlas-referencia-17.ppm')
ok(all(cel(ref, 128, i, 8) == cel(img, 128, i, 8) for i in range(18)), 'celulas 0..17 iguais, byte a byte, as da referencia')
for i in (18, 19, 21):
    c = cel(img, 128, i, 8)
    ok(M not in c and len(set(c)) > 1, 'celula %d (wepinky) sem magenta e nao uniforme' % i)
f = cel(img, 128, 20, 8)
ok(M in f and len(set(f)) > 2, 'celula 20 (folha do wepinky) com vazados magenta')
for i in (22, 23, 24):
    c = cel(img, 128, i, 8)
    ok(M in c and len(set(c)) > 2 and set(c) != {M}, 'celula %d (planta do wepinky) com magenta e com desenho' % i)
v = cel(img, 128, 22, 8)
ok(v[0] == M and v[15*16+15] == M and v[7*16+7] != M, 'celula 22: canto magenta, petala no centro pintada')
c = cel(img, 128, 23, 8)
ok(all(any(c[y*16+x] != M for x in range(16)) for y in range(4)), 'celula 23: ha fita em cada uma das 4 primeiras linhas (a corrente continua)')
t = cel(img, 128, 24, 8)
ok(all(t[y*16+7] != M for y in range(0, 16)), 'celula 24: cabo e cerdas sem interrupcao na coluna 7')
for i in (25, 26, 27):
    c = cel(img, 128, i, 8)
    ok(M in c and len(set(c)) > 2, 'celula %d (planta da grama) com magenta e com desenho' % i)
    ok(any(p != M for p in c[15*16:]), 'celula %d: encosta no chao' % i)
for i in range(28, 34):
    c = cel(img, 128, i, 8)
    ok(M not in c and len(set(c)) > 2, 'celula %d (fabrica) sem magenta e nao uniforme' % i)
ok(all(p == (0, 0, 0) for i in range(34, 64) for p in cel(img, 128, i, 8)), 'celulas 34..63 pretas')
antes = open('atlas.ppm', 'rb').read()
subprocess.run([sys.executable, 'tools/atlas/gera-atlas.py'], check=True)
ok(open('atlas.ppm', 'rb').read() == antes, 'gerar de novo da bytes identicos')
sys.exit(1 if falhas else 0)
