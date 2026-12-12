/* Provisório: o bloco de declarações antecipadas do mine.c original, copiado
   sem alteração. Cada módulo novo leva as suas declarações para o próprio .h
   e este arquivo some quando o último módulo sair do mine.c. Contém `static`
   de propósito, por isso o check-cabecalhos o dispensa enquanto existir. */
#ifndef DECLARACOES_H
#define DECLARACOES_H

#include "geracao.h"
#include "bloco.h"
#include "texturas.h"
#include "mundo.h"
#include "corpo.h"
#include "jogador.h"
#include "iluminacao.h"
#include "camera.h"
#include "ceu.h"
#include "render.h"
#include "mira.h"
#include "itens.h"
#include "inimigos.h"
#include "audio.h"

/* ================================================================== */
/* Declarações antecipadas                                            */
/* Funções e variáveis usadas antes do ponto do arquivo em que        */
/* são definidas. Servem também de índice do que cada parte faz.      */
/* ================================================================== */

/*
 * Teclado, mouse e roda, e a atualização do movimento a cada quadro.
 * As funções de callback são registradas na GLUT por main().
 */
extern int ultimoTempo;             /* tempo da atualização anterior, em ms */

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

/* Interface e estados do jogo. */
typedef enum {
    ESTADO_MENU_PRINCIPAL,
    ESTADO_JOGANDO,
    ESTADO_PAUSADO,
    ESTADO_INSTRUCOES
} EstadoJogo;

extern EstadoJogo estadoJogo;
extern int botaoSelecionado;

void iniciaInterface(void);
void terminaInterface(void);
void abreMenu(void);
void fechaMenu(void);
void alternaMenu(void);
void desenhaInterface(void);
void movimentoInterface(int x, int y);

/*
 * Mira no centro da tela e informações provisórias no título da janela
 * (a interface completa fica para a semana 10).
 */
extern int tituloSujo;              /* 1: refazer o título no próximo quadro */

void desenhaMira(void);
void atualizaTitulo(int fps);
const char *nomeDoTipo(int tipo);

#endif /* DECLARACOES_H */
