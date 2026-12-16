/* Objetivo do jogo: salvar os perfuminhos do moedor. Conta os resgates, aponta
   a fábrica mais próxima e decide a vitória. */
#ifndef OBJETIVO_H
#define OBJETIVO_H

#include "jogo.h"

typedef struct {
    int   resgates;                 /* perfuminhos salvos, até META_RESGATES */
    int   perdidos;                 /* os que caíram no moedor com o jogador por perto */
    float tempo;                    /* s de jogo até cumprir */
    int   cumprido;
    float festa;                    /* s de confete que faltam até a tela de vitória */
    float acumuladorConfete;
    /* a bússola: a fábrica mais próxima, procurada a cada INTERVALO_BUSSOLA */
    int   achouFabrica, naFabrica;
    float alvoX, alvoZ;
    float proximaBusca;
} Objetivo;

extern Objetivo objetivo;

int   objetivoCumprido(int resgates);                   /* a condição de vitória */
void  contaResgate(void);
void  contaPerda(void);
void  atualizaObjetivo(float dt);
void  reiniciaObjetivo(void);
float rumoDoAlvo(float dx, float dz, float yaw);        /* graus: 0 em frente, 90 à direita */

#endif /* OBJETIVO_H */
