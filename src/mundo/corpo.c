#include "jogo.h"
#include "mundo/mundo.h"
#include "mundo/corpo.h"
#include "mundo/cerca.h"
#include "mundo/tocha.h"
#include "render/bloco.h"

/* ================================================================== */
/* COLISÃO                                                            */
/*                                                                    */
/* A colisão com o mundo: que blocos são sólidos, se uma caixa cabe   */
/* numa posição e como aplicar um deslocamento sem atravessar         */
/* paredes. Vale para o personagem, os inimigos e os itens.           */
/* ================================================================== */


/* ------------------------------------------------------------------ */
/* Uma célula impede a passagem? Abaixo do fundo e em pedaço ainda    */
/* não gerado conta como sólido, para ninguém cair por um buraco que  */
/* ainda não existe; acima do teto deixa passar. Dentro, VAZIO, AGUA  */
/* e as plantas (ehPlanta) deixam passar.                             */
/* ------------------------------------------------------------------ */

int blocoSolido(int x, int y, int z)
{
    int tipo;

    if (y < 0) return 1;                    /* abaixo do fundo: piso */
    if (y >= ALTURA_MUNDO) return 0;        /* acima do teto: ar */
    if (!pedacoEm(pedacoDe(x), pedacoDe(z))) return 1;  /* não gerado */

    tipo = blocoNoMundo(x, y, z);
    return tipo != VAZIO && tipo != AGUA && !ehPlanta(tipo) &&
           !ehTocha(tipo);   /* a tocha se atravessa */
}

/* O corpo está na água? Olha o bloco dos pés (um pouco acima, para o   */
/* corpo parado sobre o fundo não escapar por arredondamento) e o de    */
/* cima: assim vale tanto na água rasa quanto com o corpo submerso.     */
int corpoNaAgua(const Corpo *c)
{
    int bx = (int)floorf(c->x), by = (int)floorf(c->y + 0.1f), bz = (int)floorf(c->z);

    return blocoNoMundo(bx, by, bz) == AGUA || blocoNoMundo(bx, by + 1, bz) == AGUA;
}

/* ------------------------------------------------------------------ */
/* Segmento contra os blocos: percurso em grade (Amanatides e Woo).   */
/* Do ponto o, na direção unitária d, até a distância fim, visita as  */
/* células na ordem em que o segmento as cruza, sem pular nenhuma:    */
/* em cada eixo guarda a distância até a próxima fronteira (tMax) e   */
/* a distância entre fronteiras (tDelta), e avança no eixo cuja       */
/* fronteira vem antes. Serve ao que anda rápido (a flecha), que num  */
/* quadro lento daria um passo maior que uma parede fina.             */
/* Devolve 1 e a distância de entrada na primeira célula sólida. Se a */
/* célula de partida for sólida, o acerto é em t = 0; se não for, ela */
/* não conta.                                                         */
/* ------------------------------------------------------------------ */

int segmentoContraBlocos(float ox, float oy, float oz, float dx, float dy, float dz,
                         float fim, float *t)
{
    const float o[3] = { ox, oy, oz };
    const float d[3] = { dx, dy, dz };
    int   cel[3], passo[3], eixo, n;
    float tMax[3], tDelta[3], atual = 0.0f;

    for (eixo = 0; eixo < 3; eixo++) {
        cel[eixo] = (int)floorf(o[eixo]);
        if (fabsf(d[eixo]) < 1e-8f) {
            passo[eixo] = 0;
            tMax[eixo] = tDelta[eixo] = 1.0e30f;        /* nunca cruza */
        } else if (d[eixo] > 0.0f) {
            passo[eixo] = 1;
            tDelta[eixo] = 1.0f / d[eixo];
            tMax[eixo] = ((float)(cel[eixo] + 1) - o[eixo]) * tDelta[eixo];
        } else {
            passo[eixo] = -1;
            tDelta[eixo] = -1.0f / d[eixo];
            tMax[eixo] = (o[eixo] - (float)cel[eixo]) * tDelta[eixo];
        }
    }

    if (blocoSolido(cel[0], cel[1], cel[2])) { *t = 0.0f; return 1; }

    /* cada passo cruza uma fronteira; o teto evita laço sem fim */
    for (n = 0; n < 4096; n++) {
        eixo = (tMax[0] < tMax[1]) ? (tMax[0] < tMax[2] ? 0 : 2)
                                   : (tMax[1] < tMax[2] ? 1 : 2);
        atual = tMax[eixo];
        if (atual > fim) return 0;
        cel[eixo] += passo[eixo];
        tMax[eixo] += tDelta[eixo];
        if (blocoSolido(cel[0], cel[1], cel[2])) { *t = atual; return 1; }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* Detecção de colisão: a caixa do personagem (AABB, alinhada aos     */
/* eixos, sem girar) com os pés em (x, y, z) toca algum bloco sólido? */
/* Em cada eixo a caixa cobre as células de floor(min) a floor(max),  */
/* e basta consultar essas células na matriz.                         */
/*                                                                    */
/* A cerca é a exceção: ela não enche a célula. Sua colisão é o poste */
/* mais os braços (mundo/cerca), com ALTURA_COLISAO_CERCA, 1,5 bloco, */
/* então a caixa do personagem é comparada com as caixas dela, e não  */
/* com a célula inteira. Como a cerca passa do topo da própria        */
/* célula, a varredura começa uma camada abaixo dos pés (y0 - 1),     */
/* onde só uma cerca de verdade conta.                                */
/*                                                                    */
/* floorf, e não (int), porque o cast erra para coordenadas           */
/* negativas. FOLGA para que encostar numa face não conte como        */
/* sobrepor.                                                          */
/* ------------------------------------------------------------------ */

#define FOLGA 0.001f    /* encostar não é sobrepor */
#define SEM_TOQUE (-1.0e9f)   /* "nenhuma caixa da cerca foi tocada" */

/* A célula guarda mesmo uma cerca? Fora do mundo e em pedaço não gerado, não */
static int ehCerca(int cx, int cy, int cz)
{
    if (cy < 0 || cy >= ALTURA_MUNDO) return 0;
    if (!pedacoEm(pedacoDe(cx), pedacoDe(cz))) return 0;
    return blocoNoMundo(cx, cy, cz) == CERCA;
}

/* A caixa (pés em x, y, z) encosta nas caixas da cerca da célula (cx, cy, cz)?
   Devolve o topo, em coordenada do mundo, da mais alta que ela sobrepõe, ou
   SEM_TOQUE. O topo serve a quem desce e precisa saber onde apoiar os pés. */
static float topoDaCercaTocada(int cx, int cy, int cz,
                               float x, float y, float z, float largura, float altura)
{
    CaixaCerca caixas[MAX_CAIXAS_CERCA];
    float meia = largura / 2.0f, topo = SEM_TOQUE;
    int n = caixasDeColisaoDaCerca(ligacoesDaCerca(cx, cy, cz), ALTURA_COLISAO_CERCA, caixas);
    int i;

    for (i = 0; i < n; i++) {
        if (x - meia + FOLGA < cx + caixas[i].max[0] && x + meia - FOLGA > cx + caixas[i].min[0] &&
            y                 < cy + caixas[i].max[1] && y + altura - FOLGA > cy + caixas[i].min[1] &&
            z - meia + FOLGA < cz + caixas[i].max[2] && z + meia - FOLGA > cz + caixas[i].min[2]) {
            if (cy + caixas[i].max[1] > topo) topo = cy + caixas[i].max[1];
        }
    }
    return topo;
}

/* Caixa qualquer, de largura x altura x largura, com os pés em
   (x, y, z). Serve ao personagem, aos inimigos e aos itens. */
int caixaLivre(float x, float y, float z, float largura, float altura)
{
    float meia = largura / 2.0f;
    int x0 = (int)floorf(x - meia), x1 = (int)floorf(x + meia - FOLGA);
    int y0 = (int)floorf(y),        y1 = (int)floorf(y + altura - FOLGA);
    int z0 = (int)floorf(z - meia), z1 = (int)floorf(z + meia - FOLGA);
    int cx, cy, cz;

    for (cx = x0; cx <= x1; cx++)
        for (cy = y0 - 1; cy <= y1; cy++)
            for (cz = z0; cz <= z1; cz++) {
                if (ehCerca(cx, cy, cz)) {
                    if (topoDaCercaTocada(cx, cy, cz, x, y, z, largura, altura) != SEM_TOQUE)
                        return 0;           /* a caixa toca o poste ou um braço */
                } else if (cy >= y0 && blocoSolido(cx, cy, cz)) {
                    return 0;               /* a caixa toca um bloco sólido */
                }
            }
    return 1;
}

/* Onde apoiar os pés de uma caixa que desceu até a altura ny e ficou presa:
   o maior topo entre o que ela toca. Bloco comum: topo da célula (célula + 1);
   cerca: topo da colisão dela (célula + 1,5). Sem cerca por perto o resultado
   é o mesmo floorf(ny) + 1 de antes. */
static float topoDeApoio(float x, float ny, float z, float largura, float altura)
{
    float meia = largura / 2.0f, melhor = SEM_TOQUE, t;
    int fy = (int)floorf(ny);
    int x0 = (int)floorf(x - meia), x1 = (int)floorf(x + meia - FOLGA);
    int z0 = (int)floorf(z - meia), z1 = (int)floorf(z + meia - FOLGA);
    int cx, cy, cz;

    for (cx = x0; cx <= x1; cx++)
        for (cz = z0; cz <= z1; cz++)
            for (cy = fy - 1; cy <= fy; cy++) {
                if (ehCerca(cx, cy, cz)) {
                    t = topoDaCercaTocada(cx, cy, cz, x, ny, z, largura, altura);
                } else if (cy == fy && blocoSolido(cx, cy, cz)) {
                    t = fy + 1.0f;
                } else {
                    continue;
                }
                if (t > melhor) melhor = t;
            }
    return melhor == SEM_TOQUE ? fy + 1.0f : melhor;
}

/* ------------------------------------------------------------------ */
/* Resposta à colisão: o movimento é testado antes de ser aplicado,   */
/* um eixo por vez (x, z, y). Se um eixo bloqueia, os outros          */
/* continuam, e a caixa desliza rente à parede em vez de travar       */
/* na diagonal.                                                       */
/*                                                                    */
/* Deslocamentos maiores que PASSO_MAXIMO são divididos em pedaços,   */
/* para nenhum teste saltar por cima de uma parede (tunelamento).     */
/*                                                                    */
/* No eixo vertical (semana 9) o teste é o mesmo, mas a resposta diz  */
/* mais: descendo e bloqueado, há chão sob os pés, e a caixa é        */
/* apoiada no topo do bloco (ou da cerca, que tem 1,5 de altura);     */
/* subindo e bloqueado, a cabeça bateu no teto. moveCaixa devolve os  */
/* eixos bloqueados (BLOQ_), e quem chama zera a velocidade vertical. */
/* ------------------------------------------------------------------ */

/* Aplica um pedaço do deslocamento, já pequeno o bastante para não
   atravessar paredes */
static int movePedaco(float *x, float *y, float *z, float largura, float altura,
                      float dx, float dy, float dz)
{
    int bloqueios = 0;

    if (caixaLivre(*x + dx, *y, *z, largura, altura)) *x += dx;
    else if (dx != 0.0f) bloqueios |= BLOQ_X;

    if (caixaLivre(*x, *y, *z + dz, largura, altura)) *z += dz;
    else if (dz != 0.0f) bloqueios |= BLOQ_Z;

    if (caixaLivre(*x, *y + dy, *z, largura, altura)) {
        *y += dy;
    } else if (dy < 0.0f) {
        /* o passo é menor que 1 bloco, então os pés entraram só na célula
           de y = floor(y + dy) (ou na cerca logo abaixo, que passa do topo
           da célula): o mais alto que a caixa tocaria é o novo chão */
        *y = topoDeApoio(*x, *y + dy, *z, largura, altura);
        bloqueios |= BLOQ_BAIXO;
    } else if (dy > 0.0f) {
        bloqueios |= BLOQ_CIMA;
    }
    return bloqueios;
}

int moveCaixa(float *x, float *y, float *z, float largura, float altura,
              float dx, float dy, float dz)
{
    float comprimento = sqrtf(dx * dx + dy * dy + dz * dz);
    int pedacos = (int)ceilf(comprimento / PASSO_MAXIMO);
    int bloqueios = 0, i;

    if (pedacos < 1) pedacos = 1;           /* parado: um pedaço nulo */

    for (i = 0; i < pedacos; i++)
        bloqueios |= movePedaco(x, y, z, largura, altura,
                                dx / pedacos, dy / pedacos, dz / pedacos);
    return bloqueios;
}

/* moveCaixa aplicada à caixa do corpo; quem chama decide o que fazer
   com vy e noChao a partir dos bloqueios devolvidos */
int moveCorpo(Corpo *c, float dx, float dy, float dz)
{
    return moveCaixa(&c->x, &c->y, &c->z, c->largura, c->altura, dx, dy, dz);
}
