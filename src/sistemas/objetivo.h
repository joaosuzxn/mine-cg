/* Objetivo do jogo: a caça no pântano. Conta os jacarés derrotados, aponta
   o pântano mais próximo e decide a vitória. */
#ifndef OBJETIVO_H
#define OBJETIVO_H

#include "jogo.h"

typedef struct {
    int   jacares;                  /* derrotados pelo jogador, até META_JACARES */
    float tempo;                    /* s de jogo até cumprir */
    int   cumprido;
    float festa;                    /* s de confete que faltam até a tela de vitória */
    float acumuladorConfete;
    /* a bússola: o pântano mais próximo, procurado a cada INTERVALO_BUSSOLA */
    int   achouPantano, noPantano;
    float alvoX, alvoZ;
    float proximaBusca;
} Objetivo;

extern Objetivo objetivo;

int   objetivoCumprido(int jacares);                    /* a condição de vitória */
void  contaInimigoDerrotado(int tipo);                  /* golpe ou tiro do jogador que matou */
void  atualizaObjetivo(float dt);
void  reiniciaObjetivo(void);
int   procuraPantano(float x, float z, float *px, float *pz);
float rumoDoAlvo(float dx, float dz, float yaw);        /* graus: 0 em frente, 90 à direita */

#endif /* OBJETIVO_H */
