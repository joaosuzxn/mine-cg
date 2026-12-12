/* Itens soltos: o cubo que um bloco quebrado deixa, a física dele e a coleta. */
#ifndef ITENS_H
#define ITENS_H

#include "jogo.h"
#include "mundo/corpo.h"

typedef struct {
    Corpo corpo;                    /* corpo.y é a base do cubo */
    float idade;                    /* s desde que apareceu */
    int   tipo;
} Item;

typedef struct {
    Item lista[MAX_ITENS];
    int  num;
} Itens;

extern Itens itens;

void criaItem(int tipo, float x, float y, float z);
void atualizaItens(float dt);
void desenhaItens(void);

#endif /* ITENS_H */
