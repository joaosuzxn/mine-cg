/* Inimigos (zumbis): estrutura, surgimento à noite, perseguição, desenho
   articulado e combate. */
#ifndef INIMIGOS_H
#define INIMIGOS_H

#include "jogo.h"
#include "mundo/corpo.h"

typedef struct {
    Corpo corpo;                    /* pés (x, y, z) no centro da caixa */
    float kx, kz;                   /* velocidade do recuo, decai sozinha */
    float yaw;                      /* orientação, como a da câmera */
    float fase, amplitude;          /* animação das pernas */
    float ferido;                   /* s restantes de vermelho */
    int   vida;
} Inimigo;

typedef struct {
    Inimigo lista[MAX_INIMIGOS];
    int     num;
    float   tempoSurgir;            /* s até a próxima tentativa de surgir um */
    float   tempoSumir;             /* s até o próximo sumir de dia */
} Inimigos;

extern Inimigos inimigos;

int  raioContraCaixa(float ox, float oy, float oz, float dx, float dy, float dz,
                     const float minimo[3], const float maximo[3], float *entrada);
int  criaInimigo(float x, float y, float z);
void atualizaInimigo(Inimigo *e, float dt);
void atualizaInimigos(float dt);
void desenhaInimigo(const Inimigo *e);
void atacaInimigo(int i);

#endif /* INIMIGOS_H */
