/* Teclado, mouse e roda, e a atualização do movimento a cada quadro.
   As funções de callback são registradas na GLUT por main(). */
#ifndef ENTRADA_H
#define ENTRADA_H

#include "jogo.h"

typedef struct {
    int teclas[256];                /* teclas de caractere: 1 pressionada, 0 solta */
    int especiais[256];             /* teclas especiais (setas, F5): idem */
    int ultimoTempo;                /* tempo da atualização anterior, em ms */
    float dtDoQuadro;               /* o dt da última atualizaJogo, para o áudio */
} Entrada;

extern Entrada entrada;

/* teclado */
void teclado(unsigned char tecla, int x, int y);
void tecladoSolto(unsigned char tecla, int x, int y);
void especial(int tecla, int x, int y);
void especialSolto(int tecla, int x, int y);

/* mouse */
void movimentoMouse(int x, int y);
void capturaCursor(void);
void liberaCursor(void);
void alternaCaptura(void);
void cliqueMouse(int botao, int estado, int x, int y);
void entradaJanela(int estado);
void mudaZoom(int direcao);
void rodaMouse(int roda, int direcao, int x, int y);

/* atualização */
void atualiza(void);

#endif /* ENTRADA_H */
