/* A explosão: abre uma esfera no terreno, fere e empurra todos os que estão
   no raio de dano (zumbis, explosivos, arqueiros e o jogador) e deixa fumaça e som. */
#ifndef EXPLOSAO_H
#define EXPLOSAO_H

#include "jogo.h"

int explode(float cx, float cy, float cz);   /* 1 se o jogador morreu e reapareceu */
int danoDaExplosao(float d);                 /* dano a d blocos do centro */
int celulaExplode(int tipo, int y);          /* 1 se a célula some na explosão */

#endif /* EXPLOSAO_H */
