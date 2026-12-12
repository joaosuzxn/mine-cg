/* Iluminação fixa (OpenGL 1.0): a luz do cenário, os materiais e a
   demonstração isolada da tecla I (cubo e coluna). */
#ifndef ILUMINACAO_H
#define ILUMINACAO_H

#include "jogo.h"

extern int   modoDemonstracao;      /* 0: mundo; 1: cubo e coluna isolados */
extern int   modoComponentesLuz;    /* 1: ambiente; 2: + difusa; 3: todas */
extern int   modoLuzPontual;        /* 1: lâmpada pontual (tecla O); 0: sol ou lua */
extern int   modoSombreamento;      /* GL_FLAT ou GL_SMOOTH */
extern float anguloDemonstracao;    /* giro do cubo e da coluna, em graus */
extern int   emissaoDemo;           /* tecla E: o cubo da demonstração emite luz */

void atualizaComponentesLuz(void);
void inicializaIluminacao(void);
void defineLuzDoCenario(void);      /* depois de posicionaCamera: a luz é do mundo */
void aplicaMaterial(int tipo);
void desenhaDemonstracao(void);

#endif /* ILUMINACAO_H */
