/* Interface 2D: estados do jogo (menus), botões, barra de itens, corações,
   informações em tela, mira e título da janela. */
#ifndef INTERFACE_H
#define INTERFACE_H

#include "jogo.h"
#include "render/texturas.h"

typedef enum {
    ESTADO_MENU_PRINCIPAL,
    ESTADO_JOGANDO,
    ESTADO_PAUSADO,
    ESTADO_INSTRUCOES,
    ESTADO_CATALOGO,                /* semana 10: escolhe o bloco de cada espaço */
    ESTADO_MORTO,                   /* a vida acabou: RENASCER ou SAIR */
    ESTADO_VITORIA                  /* objetivo cumprido */
} EstadoJogo;

typedef struct {
    EstadoJogo estado;
    int botaoSelecionado;
    int fpsExibido;                 /* FPS mostrado no texto da interface */
    int tituloSujo;                 /* 1: refazer o título no próximo quadro */
    TexturaUI logo, subtitulo, versao;      /* imagens do menu principal */
    int inicioContagem;             /* início da contagem de FPS, em ms */
    int quadros;                    /* quadros desenhados desde inicioContagem */
    int fps;                        /* quadros no último segundo, para o título */
} Interface;

extern Interface ui;

void carregaTexturasUI(void);       /* lê as imagens do menu para ui */
void iniciaInterface(void);
void terminaInterface(void);
void abreMenu(void);
void fechaMenu(void);
void alternaMenu(void);
void mostraTela(EstadoJogo estado); /* morte e vitória: para o jogo e solta o cursor */
void abreCatalogo(void);            /* tecla C: só age jogando; fechar = fechaMenu() */
void cliqueCatalogo(int x, int y);  /* clique esquerdo; (x, y) como o GLUT dá */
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
