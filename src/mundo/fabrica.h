/* A fábrica do WePinky: onde fica (função pura da semente), a construção no
   pedaço em geração e os moedores, com o que o jogador já quebrou. */
#ifndef FABRICA_H
#define FABRICA_H

#include "jogo.h"

typedef struct { int x, z; } Fabrica;       /* o canto de menor x e z das paredes */

int  fabricaDaRegiao(int rx, int rz, Fabrica *f);   /* 0 se a região não tem */
int  fabricaPerto(float x, float z, Fabrica *f);    /* a mais próxima, só nas 3 x 3 regiões em volta */
int  procuraFabrica(float x, float z, Fabrica *f);  /* a mais próxima com moedor inteiro */
int  naAreaDaFabrica(int x, int z, int margem);     /* a coluna está na fábrica ou a até margem dela */
void constroiFabrica(int px, int pz);               /* passo de geraPedaco */

void moedorDaLinha(const Fabrica *f, int linha, int *x, int *y, int *z);
int  moedorInteiro(const Fabrica *f, int linha);
void consertaMoedores(void);                        /* nova partida: todos de volta */

#endif /* FABRICA_H */
