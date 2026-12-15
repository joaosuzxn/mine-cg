/* Corpo: colisão de uma caixa (AABB) com os blocos do mundo e o movimento
   dela, um eixo por vez. Serve ao personagem, aos inimigos e aos itens. */
#ifndef CORPO_H
#define CORPO_H

#include "jogo.h"

/* resultado de moveCaixa: eixos em que o movimento foi barrado */
#define BLOQ_X     1
#define BLOQ_Z     2
#define BLOQ_BAIXO 4                /* desceu e achou chão */
#define BLOQ_CIMA  8                /* subiu e bateu a cabeça */

/* O que todo ser que se move tem em comum: onde estão os pés, a velocidade
   vertical, o tamanho da caixa e se há chão embaixo. O personagem, os
   itens soltos e os zumbis guardam um Corpo e usam moveCorpo. */
typedef struct {
    float x, y, z;      /* pés, centro da caixa em x e z */
    float vy;           /* velocidade vertical, blocos/s */
    float largura, altura;
    int   noChao;       /* 1 se apoiado num bloco */
} Corpo;

int  blocoSolido(int x, int y, int z);
int  caixaLivre(float x, float y, float z, float largura, float altura);
int  moveCaixa(float *x, float *y, float *z, float largura, float altura,
               float dx, float dy, float dz);
int  segmentoContraBlocos(float ox, float oy, float oz, float dx, float dy, float dz,
                          float fim, float *t);    /* d unitário; 1 e a distância até o 1º bloco sólido */
int  corpoNaAgua(const Corpo *c);   /* 1 se os pés (ou o bloco de cima) estão em água */
int  moveCorpo(Corpo *c, float dx, float dy, float dz); /* moveCaixa nos campos de c; devolve BLOQ_* */

#endif /* CORPO_H */
