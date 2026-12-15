/* Flechas: o que o arqueiro atira. Voam em arco, ferem o jogador se o
   cruzam e se cravam no primeiro bloco sólido, onde somem depois de uns
   segundos. */
#ifndef FLECHAS_H
#define FLECHAS_H

#include "jogo.h"

typedef struct {
    float x, y, z;                  /* a ponta */
    float vx, vy, vz;               /* blocos/s; cravada guarda a de quando cravou (orientação) */
    float tempo;                    /* s de voo, ou s desde que cravou */
    int   cravada;
    int   bx, by, bz;               /* cravada: a célula que a segura */
} Flecha;

typedef struct {
    Flecha lista[MAX_FLECHAS];
    int    num;
} Flechas;

extern Flechas flechas;

void atiraFlecha(float x, float y, float z, float vx, float vy, float vz);
int  atualizaFlechas(float dt);                 /* 1 se o jogador morreu */
void desenhaFlechas(void);
void direcaoDaFlecha(float ox, float oy, float oz, float ax, float ay, float az,
                     float desvioGraus, float saida[3]);

#endif /* FLECHAS_H */
