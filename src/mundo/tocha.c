/* tocha.c — regras da tocha: que tipo colocar em cada face, qual célula a
   segura, o que pode segurá-la e a caixa usada pela mira e pelo contorno.
   Só lógica pura: não lê o mundo (quem chama passa os tipos). */
#include "jogo.h"
#include "mundo/tocha.h"
#include "render/bloco.h"

/* 1 para a tocha de chão e para as quatro de parede */
int ehTocha(int tipo)
{
    return tipo >= TOCHA && tipo <= TOCHA_OESTE;
}

/* (dx, dy, dz) = célula anterior do raio − célula atingida, ou seja, a
   direção da face clicada. Em cima: tocha em pé. Nos lados: tocha de
   parede apontando para fora. Embaixo não cabe tocha: devolve VAZIO. */
int tochaDaFace(int dx, int dy, int dz)
{
    if (dy > 0) return TOCHA;
    if (dy < 0) return VAZIO;
    if (dx > 0) return TOCHA_LESTE;
    if (dx < 0) return TOCHA_OESTE;
    if (dz > 0) return TOCHA_SUL;
    if (dz < 0) return TOCHA_NORTE;
    return VAZIO;
}

/* A célula que segura a tocha em (x, y, z): a de baixo, ou a do lado
   oposto ao que a tocha aponta */
void apoioDaTocha(int tipo, int x, int y, int z, int *ax, int *ay, int *az)
{
    *ax = x; *ay = y; *az = z;
    switch (tipo) {
        case TOCHA_NORTE: *az = z + 1; break;
        case TOCHA_SUL:   *az = z - 1; break;
        case TOCHA_LESTE: *ax = x - 1; break;
        case TOCHA_OESTE: *ax = x + 1; break;
        default:          *ay = y - 1; break;
    }
}

/* No chão, vale bloco opaco ou a cerca (o poste a segura); na parede,
   só bloco opaco */
int apoioAceitaTocha(int tipoApoio, int tipoTocha)
{
    if (blocoOpaco(tipoApoio)) return 1;
    return tipoTocha == TOCHA && tipoApoio == CERCA;
}

/* Caixa de mira e de contorno, relativa à célula. No chão, o palito
   (6/16 a 10/16, até 10/16 de altura). Na parede, a caixa que envolve o
   palito inclinado desenhado por facesDaTocha (mesmas constantes TOCHA_*) e
   encosta na face do apoio. Escrita para o leste e espelhada nas outras. */
void caixaDaTocha(int tipo, CaixaCerca *c)
{
    /* leste: o apoio está em x - 1, então a caixa encosta em x = 0. Os quatro
       cantos do palito inclinado dão: x de 0 a 2w*cos + H*sen, y de
       base - w*sen a base + H*cos + w*sen */
    float l0 = 0.0f;
    float l1 = 2 * TOCHA_MEIO_LADO * TOCHA_COS + TOCHA_ALTURA * TOCHA_SEN;
    float a0 = TOCHA_BASE_PAREDE - TOCHA_MEIO_LADO * TOCHA_SEN;
    float a1 = TOCHA_BASE_PAREDE + TOCHA_ALTURA * TOCHA_COS + TOCHA_MEIO_LADO * TOCHA_SEN;
    float p0 = 0.5f - TOCHA_MEIO_LADO, p1 = 0.5f + TOCHA_MEIO_LADO;

    switch (tipo) {
        case TOCHA_LESTE:
            c->min[0] = l0; c->max[0] = l1; c->min[2] = p0; c->max[2] = p1; break;
        case TOCHA_OESTE:
            c->min[0] = 1 - l1; c->max[0] = 1 - l0; c->min[2] = p0; c->max[2] = p1; break;
        case TOCHA_SUL:
            c->min[2] = l0; c->max[2] = l1; c->min[0] = p0; c->max[0] = p1; break;
        case TOCHA_NORTE:
            c->min[2] = 1 - l1; c->max[2] = 1 - l0; c->min[0] = p0; c->max[0] = p1; break;
        default:    /* TOCHA: em pé no meio da célula */
            c->min[0] = c->min[2] = 0.5f - TOCHA_MEIO_CAIXA;
            c->max[0] = c->max[2] = 0.5f + TOCHA_MEIO_CAIXA;
            c->min[1] = 0.0f; c->max[1] = TOCHA_ALTURA;
            return;
    }
    c->min[1] = a0; c->max[1] = a1;
}
