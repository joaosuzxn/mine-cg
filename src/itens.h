/* Itens soltos: o cubo que um bloco quebrado deixa, a física dele e a coleta. */
#ifndef ITENS_H
#define ITENS_H

#include "jogo.h"

typedef struct {
    float x, y, z;                  /* y é a base do cubo */
    float vy;                       /* velocidade vertical */
    float idade;                    /* s desde que apareceu */
    int   tipo;
} Item;

extern Item itens[MAX_ITENS];
extern int  numItens;

void criaItem(int tipo, float x, float y, float z);
void atualizaItens(float dt);
void desenhaItens(void);

#endif /* ITENS_H */
