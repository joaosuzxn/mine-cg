/* Interface 2D: estados do jogo (menus), botões, barra de itens, corações,
   informações em tela, mira e título da janela. As três TexturaUI do menu
   continuam em texturas.h até a interface virar uma struct (fase 3). */
#ifndef INTERFACE_H
#define INTERFACE_H

#include "jogo.h"

typedef enum {
    ESTADO_MENU_PRINCIPAL,
    ESTADO_JOGANDO,
    ESTADO_PAUSADO,
    ESTADO_INSTRUCOES
} EstadoJogo;

extern EstadoJogo estadoJogo;
extern int botaoSelecionado;
extern int fpsExibido;              /* FPS mostrado no texto da interface */
extern int tituloSujo;              /* 1: refazer o título no próximo quadro */

void iniciaInterface(void);
void terminaInterface(void);
void abreMenu(void);
void fechaMenu(void);
void alternaMenu(void);
void desenhaInterface(void);
void movimentoInterface(int x, int y);

/* botões do menu atual, usados pelo clique do mouse (entrada.c) */
int  numeroBotoesTela(void);
void acionaBotaoTela(int indice);
int  pontoNoBotao(int x, int y, int indice);

void desenhaMira(void);
void atualizaTitulo(int fps);
const char *nomeDoTipo(int tipo);

#endif /* INTERFACE_H */
