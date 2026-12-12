/* Corpo: colisão de uma caixa (AABB) com os blocos do mundo e o movimento
   dela, um eixo por vez. Serve ao personagem, aos inimigos e aos itens. */
#ifndef CORPO_H
#define CORPO_H

/* resultado de moveCaixa: eixos em que o movimento foi barrado */
#define BLOQ_X     1
#define BLOQ_Z     2
#define BLOQ_BAIXO 4                /* desceu e achou chão */
#define BLOQ_CIMA  8                /* subiu e bateu a cabeça */

int  blocoSolido(int x, int y, int z);
int  caixaLivre(float x, float y, float z, float largura, float altura);
int  moveCaixa(float *x, float *y, float *z, float largura, float altura,
               float dx, float dy, float dz);

#endif /* CORPO_H */
