/* tocha.h — a tocha: tipos de chão e de parede, quem a segura e a caixa de mira */
#ifndef TOCHA_H
#define TOCHA_H

#include "jogo.h"
#include "mundo/cerca.h"    /* CaixaCerca: caixa alinhada aos eixos, de 0 a 1 */

int ehTocha(int tipo);
int tochaDaFace(int dx, int dy, int dz);
void apoioDaTocha(int tipo, int x, int y, int z, int *ax, int *ay, int *az);
int apoioAceitaTocha(int tipoApoio, int tipoTocha);
void caixaDaTocha(int tipo, CaixaCerca *c);

#endif
