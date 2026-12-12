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

/* ================================================================== */
/* Declarações antecipadas                                            */
/* Funções e variáveis usadas antes do ponto do arquivo em que        */
/* são definidas. Servem também de índice do que cada parte faz.      */
/* ================================================================== */

/* Semana 11: áudio e partículas (ver ÁUDIO E PARTÍCULAS) */
#define S11_CAPACIDADE 768          /* partículas vivas ao mesmo tempo */
int  s11_init(void);
void s11_shutdown(void);
void s11_audio_pause(void);
void s11_update(float dt, float x, float y, float z,
                float cx, float cy, float cz,
                float dx, float dy, float dz, int blocoPes,
                int noChao, float noiteMix, float gravidade,
                float fx, float fy, float fz,
                float ax, float ay, float az);
void s11_draw_opacas(void);
int  s11_posicao_transparente(int i, float *x, float *y, float *z);
void s11_draw_transparente(int i);
void s11_break(int tipo, float x, float y, float z);
void s11_place(int tipo, float x, float y, float z);
void s11_jump(float x, float y, float z);
void s11_collect(float x, float y, float z);
void s11_hit(float x, float y, float z);
void s11_dano_jogador(int fatal);
void s11_splash(float x, float y, float z);
void s11_land(float x, float y, float z, int blocoPes);


/*
 * Semana 9. Seleção do bloco sob a mira: percurso em grade, contorno e
 * a edição do mundo (quebrar e colocar).
 */
typedef struct {
    int   acertou;                  /* 1 se há bloco dentro do alcance */
    int   x, y, z;                  /* célula sólida atingida (quebrar) */
    int   ax, ay, az;               /* célula vazia anterior (colocar) */
    float distancia;                /* do início do raio até a célula, em blocos */
} Alvo;

extern Alvo alvo;                   /* resultado do quadro corrente */
extern int  inimigoMirado;          /* índice do inimigo sob a mira, ou -1 */

int  blocoSelecionavel(int tipo);
int  percursoEmGrade(float ox, float oy, float oz, float dx, float dy, float dz,
                     float inicio, float fim, Alvo *resultado);
void raioDaMira(float *ox, float *oy, float *oz, float *dx, float *dy, float *dz,
                float *inicio, float *fim);
void atualizaMira(void);
void desenhaContorno(void);
void quebraBloco(void);
void colocaBlocoMirado(void);
void cliqueEdicao(int botao);

/*
 * Semana 9. Itens soltos e a contagem recolhida de cada tipo.
 */
typedef struct {
    float x, y, z;                  /* y é a base do cubo */
    float vy;                       /* velocidade vertical */
    float idade;                    /* s desde que apareceu */
    int   tipo;
} Item;

extern Item itens[MAX_ITENS];
extern int  numItens;

void criaItem(int tipo, float x, float y, float z);
void atualizaItens(float dt);
void desenhaItens(void);

/*
 * Semana 9. Inimigos: estrutura, atualização, desenho e combate.
 */
typedef struct {
    float x, y, z;                  /* pés, centro da caixa */
    float vy;                       /* velocidade vertical */
    float kx, kz;                   /* velocidade do recuo, decai sozinha */
    float yaw;                      /* orientação, como a da câmera */
    float fase, amplitude;          /* animação das pernas */
    float ferido;                   /* s restantes de vermelho */
    int   vida;
} Inimigo;

extern Inimigo inimigos[MAX_INIMIGOS];
extern int     numInimigos;

int  raioContraCaixa(float ox, float oy, float oz, float dx, float dy, float dz,
                     const float minimo[3], const float maximo[3], float *entrada);
int  criaInimigo(float x, float y, float z);
void atualizaInimigo(Inimigo *e, float dt);
void atualizaInimigos(float dt);
void desenhaInimigo(const Inimigo *e);
void atacaInimigo(int i);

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
