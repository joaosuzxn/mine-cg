/* Iluminação fixa (OpenGL 1.0): a luz do cenário, os materiais e a
   demonstração isolada da tecla I (cubo e coluna). */
#ifndef ILUMINACAO_H
#define ILUMINACAO_H

#include "jogo.h"

/* Estado da demonstração da tecla I (e da luz pontual da tecla O). */
typedef struct {
    int   ativa;                    /* 0: mundo; 1: cubo e coluna isolados */
    int   componentesLuz;           /* 1: ambiente; 2: + difusa; 3: todas */
    int   luzPontual;               /* 1: lâmpada pontual (tecla O); 0: sol ou lua */
    int   sombreamento;             /* GL_FLAT ou GL_SMOOTH */
    float angulo;                   /* giro do cubo e da coluna, em graus */
} Demonstracao;

extern Demonstracao demo;

void atualizaComponentesLuz(void);
void inicializaIluminacao(void);
void defineLuzDoCenario(void);      /* depois de posicionaCamera: a luz é do mundo */
void aplicaMaterial(int tipo);
void ligaLuzDasTochas(void);        /* a cor do vértice passa a ser emissão */
void desligaLuzDasTochas(void);     /* volta ao modo de sempre */
void desenhaDemonstracao(void);

#endif /* ILUMINACAO_H */
