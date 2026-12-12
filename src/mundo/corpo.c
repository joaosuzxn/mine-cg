#include "jogo.h"
#include "mundo/mundo.h"
#include "mundo/corpo.h"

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
/* e PLANTA deixam passar.                                            */
/* ------------------------------------------------------------------ */

int blocoSolido(int x, int y, int z)
{
    int tipo;

    if (y < 0) return 1;                    /* abaixo do fundo: piso */
    if (y >= ALTURA_MUNDO) return 0;        /* acima do teto: ar */
    if (!pedacoEm(pedacoDe(x), pedacoDe(z))) return 1;  /* não gerado */

    tipo = blocoNoMundo(x, y, z);
    return tipo != VAZIO && tipo != AGUA && tipo != PLANTA;
}

/* ------------------------------------------------------------------ */
/* Detecção de colisão: a caixa do personagem (AABB, alinhada aos     */
/* eixos, sem girar) com os pés em (x, y, z) toca algum bloco sólido? */
/* Em cada eixo a caixa cobre as células de floor(min) a floor(max),  */
/* e basta consultar essas células na matriz (no máximo 12).          */
/*                                                                    */
/* floorf, e não (int), porque o cast erra para coordenadas           */
/* negativas. FOLGA para que encostar numa face não conte como        */
/* sobrepor.                                                          */
/* ------------------------------------------------------------------ */

#define FOLGA 0.001f    /* encostar não é sobrepor */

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
        for (cy = y0; cy <= y1; cy++)
            for (cz = z0; cz <= z1; cz++)
                if (blocoSolido(cx, cy, cz))
                    return 0;               /* a caixa toca um bloco sólido */
    return 1;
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
/* apoiada no topo do bloco; subindo e bloqueado, a cabeça bateu no   */
/* teto. moveCaixa devolve os eixos bloqueados (BLOQ_), e quem chama  */
/* zera a velocidade vertical.                                        */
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
           de y = floor(y + dy): o topo dela é o novo chão */
        *y = floorf(*y + dy) + 1.0f;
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
