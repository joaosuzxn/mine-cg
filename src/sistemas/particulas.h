/* Partículas (semana 11): fragmentos, fumaça, faíscas, respingos, poeira, bolhas e confete,
   num vetor fixo, desenhadas como billboards. Quem emite junto com o som
   é a fachada s11_* de audio.c. */
#ifndef PARTICULAS_H
#define PARTICULAS_H

#include "jogo.h"

#define S11_CAPACIDADE 768          /* partículas vivas ao mesmo tempo */

#define S11_FRAGMENTO 0
#define S11_FUMACA    1
#define S11_FAISCA    2
#define S11_RESPINGO  3
#define S11_POEIRA    4
#define S11_BOLHA     5             /* sobe balançando e estoura ao sair da água */
#define S11_CONFETE   6             /* da vitória: cai devagar, virando no ar */

typedef struct {
    float x, y, z, vx, vy, vz, vida, total, tamanho, r, g, b, alpha;
    int tipo, vivo;
} S11Particula;

typedef struct {
    S11Particula lista[S11_CAPACIDADE];
    uint32_t rng;                           /* sorteio das partículas */
} Particulas;

extern Particulas particulas;

float s11rand(void);
void emitir(int tipo, float x, float y, float z, int n, float r, float g, float b);
void corBloco(int t, float *r, float *g, float *b);
void atualizaParticulas(float dt, float gravidade);
void fumacaDasTochas(float dt);
int  s11_count(void);
void s11_draw_opacas(void);
int  s11_posicao_transparente(int i, float *x, float *y, float *z);
void s11_draw_transparente(int i);

#endif /* PARTICULAS_H */
