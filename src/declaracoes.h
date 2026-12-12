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
#include "entrada.h"

/* ================================================================== */
/* Declarações antecipadas                                            */
/* Funções e variáveis usadas antes do ponto do arquivo em que        */
/* são definidas. Servem também de índice do que cada parte faz.      */
/* ================================================================== */

/* Botões do menu, chamados pelo clique do mouse (provisório, até a interface sair) */
int numeroBotoesTela(void);
void acionaBotaoTela(int indice);
int pontoNoBotao(int x, int y, int indice);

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
