/* luz.c — luz por bloco.
   A tocha vale LUZ_TOCHA e cada passo para um dos 6 vizinhos tira 1; bloco opaco
   barra. A conta é uma inundação em largura numa grade de trabalho estática
   (nada é alocado por quadro) e só roda quando há tocha por perto: sem tocha,
   p->luz fica zerada e o jogo desenha como sempre desenhou. */
#include "jogo.h"
#include "mundo/luz.h"
#include "mundo/tocha.h"
#include "render/bloco.h"
#include <string.h>
#include <math.h>

Luz luz;

/* Inundação em largura. Todas as sementes valem LUZ_TOCHA e a fila é FIFO,
   então a primeira vez que uma célula é visitada já é pelo maior nível
   possível: não precisa revisitar. Sementes em coordenadas da grade. */
void inundaGrade(GradeLuz *g, const int sementes[][3], int n, int *fila)
{
    static const int viz[6][3] = { {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1} };
    int ini = 0, fim = 0, i, k;

    for (i = 0; i < n; i++) {
        int x = sementes[i][0], y = sementes[i][1], z = sementes[i][2];
        if (x < 0 || x >= LADO_GRADE || z < 0 || z >= LADO_GRADE || y < 0 || y >= ALTURA_MUNDO) continue;
        if (g->nivel[x][y][z] == LUZ_OPACO) continue;
        g->nivel[x][y][z] = LUZ_TOCHA;
        fila[fim++] = (x * ALTURA_MUNDO + y) * LADO_GRADE + z;
    }
    while (ini < fim) {
        int c = fila[ini++];
        int z = c % LADO_GRADE, y = (c / LADO_GRADE) % ALTURA_MUNDO, x = c / (LADO_GRADE * ALTURA_MUNDO);
        int atual = g->nivel[x][y][z];
        if (atual <= 1) continue;
        for (k = 0; k < 6; k++) {
            int nx = x + viz[k][0], ny = y + viz[k][1], nz = z + viz[k][2];
            if (nx < 0 || nx >= LADO_GRADE || ny < 0 || ny >= ALTURA_MUNDO ||
                nz < 0 || nz >= LADO_GRADE) continue;
            if (g->nivel[nx][ny][nz] == LUZ_OPACO || g->nivel[nx][ny][nz] >= atual - 1) continue;
            g->nivel[nx][ny][nz] = (unsigned char)(atual - 1);
            fila[fim++] = (nx * ALTURA_MUNDO + ny) * LADO_GRADE + nz;
        }
    }
}

/* Média da luz num canto de face: a = célula de fora da face, b e c = as
   laterais do canto, d = a diagonal. Opaca fica fora da média; a diagonal só
   entra se a luz chega a ela por b ou c (senão vazaria pela quina). */
float mediaDoCanto(int a, int b, int c, int d)
{
    int soma = 0, n = 0;
    if (a != LUZ_OPACO) { soma += a; n++; }
    if (b != LUZ_OPACO) { soma += b; n++; }
    if (c != LUZ_OPACO) { soma += c; n++; }
    if (d != LUZ_OPACO && (b != LUZ_OPACO || c != LUZ_OPACO)) { soma += d; n++; }
    return n ? (float)soma / (float)n : 0.0f;
}

/* Do nível à cor: cada nível a menos vale QUEDA_LUZ do anterior, e o nível da
   tocha (LUZ_TOCHA) vale a cor quente inteira. Nível 0 é preto: é a emissão que
   some da imagem, e sem tocha a imagem é a de sempre. */
void corDaLuz(float nivel, float rgb[3])
{
    float k;
    if (nivel <= 0.0f) { rgb[0] = rgb[1] = rgb[2] = 0.0f; return; }
    k = powf(QUEDA_LUZ, (float)LUZ_TOCHA - nivel);
    rgb[0] = k * COR_TOCHA_R;
    rgb[1] = k * COR_TOCHA_G;
    rgb[2] = k * COR_TOCHA_B;
}

void calculaLuzDoPedaco(Pedaco *p)
{
    Pedaco *viz[3][3];
    int dx, dz, gx, gz, y, n = 0, havia = p->temLuz, tem = 0;
    int x0 = p->px * LADO_PEDACO - LUZ_TOCHA, z0 = p->pz * LADO_PEDACO - LUZ_TOCHA;

    p->luzSuja = 0;
    for (dx = -1; dx <= 1; dx++)
        for (dz = -1; dz <= 1; dz++) {
            viz[dx + 1][dz + 1] = (dx == 0 && dz == 0) ? p : pedacoEm(p->px + dx, p->pz + dz);
            if (viz[dx + 1][dz + 1] && viz[dx + 1][dz + 1]->numTochas > 0) tem = 1;
        }
    if (!tem) {                         /* sem tocha por perto: caminho de sempre */
        memset(p->luz, 0, sizeof p->luz);   /* sempre: o slot pode vir de um pedaço iluminado */
        p->temLuz = 0;
        if (havia) p->sujo = 1;
        return;
    }

    luz.grade.x0 = x0;
    luz.grade.z0 = z0;
    for (gx = 0; gx < LADO_GRADE; gx++) {
        /* pedaço e coluna local saem da posição na grade, sem pedacoDe: a grade
           começa LUZ_TOCHA blocos antes do pedaço, então é só comparar com as bordas */
        int ix = gx < LUZ_TOCHA ? 0 : (gx < LUZ_TOCHA + LADO_PEDACO ? 1 : 2);
        int lx = gx - LUZ_TOCHA - (ix - 1) * LADO_PEDACO;
        for (gz = 0; gz < LADO_GRADE; gz++) {
            int iz = gz < LUZ_TOCHA ? 0 : (gz < LUZ_TOCHA + LADO_PEDACO ? 1 : 2);
            int lz = gz - LUZ_TOCHA - (iz - 1) * LADO_PEDACO;
            Pedaco *q = viz[ix][iz];
            if (!q) {                   /* fora do mundo gerado conta como opaco */
                for (y = 0; y < ALTURA_MUNDO; y++) luz.grade.nivel[gx][y][gz] = LUZ_OPACO;
            } else {
                for (y = 0; y < ALTURA_MUNDO; y++)
                    luz.grade.nivel[gx][y][gz] =
                        blocoOpaco(q->blocos[lx][y][lz]) ? LUZ_OPACO : 0;
            }
        }
    }

    for (dx = 0; dx < 3; dx++)
        for (dz = 0; dz < 3; dz++) {
            Pedaco *q = viz[dx][dz];
            int i;
            if (!q) continue;
            for (i = 0; i < q->numTochas; i++) {
                int sx = q->px * LADO_PEDACO + q->tochas[i][0] - x0;
                int sz = q->pz * LADO_PEDACO + q->tochas[i][2] - z0;
                if (sx < 0 || sx >= LADO_GRADE || sz < 0 || sz >= LADO_GRADE) continue;
                luz.sementes[n][0] = sx; luz.sementes[n][1] = q->tochas[i][1]; luz.sementes[n][2] = sz;
                n++;
            }
        }
    inundaGrade(&luz.grade, (const int (*)[3])luz.sementes, n, luz.fila);

    for (gx = 0; gx < LADO_PEDACO; gx++)
        for (y = 0; y < ALTURA_MUNDO; y++)
            for (gz = 0; gz < LADO_PEDACO; gz++)
                p->luz[gx][y][gz] = luz.grade.nivel[gx + LUZ_TOCHA][y][gz + LUZ_TOCHA];
    p->temLuz = 1;
    p->sujo = 1;
}

/* Marca a luz suja nos pedaços ativos do 3 x 3 em volta: a luz alcança 14 blocos */
void sujaLuzEmVolta(int px, int pz)
{
    int dx, dz;
    for (dx = -1; dx <= 1; dx++)
        for (dz = -1; dz <= 1; dz++) {
            Pedaco *q = pedacoEm(px + dx, pz + dz);
            if (q) q->luzSuja = 1;
        }
}

/* Recalcula todo pedaço com luz suja; chamada antes de gravar qualquer lista */
void atualizaLuz(void)
{
    int i;
    for (i = 0; i < MAX_PEDACOS; i++)
        if (mundo.pedacos[i].ativo && mundo.pedacos[i].luzSuja)
            calculaLuzDoPedaco(&mundo.pedacos[i]);
}

int nivelDeLuz(int x, int y, int z)
{
    Pedaco *p;
    int v;
    if (y < 0 || y >= ALTURA_MUNDO) return 0;
    p = pedacoEm(pedacoDe(x), pedacoDe(z));
    if (!p || !p->temLuz) return 0;
    v = p->luz[localDe(x)][y][localDe(z)];
    return v == LUZ_OPACO ? 0 : v;
}

int nivelBrutoDeLuz(int x, int y, int z)
{
    Pedaco *p;
    if (y < 0 || y >= ALTURA_MUNDO) return LUZ_OPACO;
    p = pedacoEm(pedacoDe(x), pedacoDe(z));
    if (!p) return LUZ_OPACO;
    if (!p->temLuz) return blocoOpaco(blocoNoMundo(x, y, z)) ? LUZ_OPACO : 0;
    return p->luz[localDe(x)][y][localDe(z)];
}
