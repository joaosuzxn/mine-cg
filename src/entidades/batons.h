/* Batons: o inimigo do WePinky. Espreita no perfume com só os olhos para fora,
   dá o bote em quem chega perto da margem e desiste quando o jogador sai. */
#ifndef BATONS_H
#define BATONS_H

#include "jogo.h"
#include "entidades/inimigos.h"

/* os estados da máquina do batom */
#define BATOM_ESPREITA 0           /* parado na água, só os olhos acima */
#define BATOM_BOTE     1           /* avança contra o jogador, de boca aberta */
#define BATOM_EM_TERRA 2           /* saiu da água atrás dele: lento, por pouco tempo */
#define BATOM_RETORNO  3           /* volta para a água, sem bater */

typedef struct {
    Inimigo base;                   /* corpo, vida, recuo e animação (primeiro campo) */
    int     estado;                 /* BATOM_* */
    float   tempoEmTerra;           /* s fora da água no estado EM_TERRA */
    float   recarga;                /* s até poder dar outro bote */
    float   bolhas;                 /* s até a próxima bolha na espreita */
    int     provocado;              /* 1 do golpe até o próximo quadro: o evento que tira a espreita */
    float   boca;                   /* 0 fechada, 1 aberta (suaviza a cada quadro) */
    int     origemX, origemZ;       /* a coluna de água onde surgiu */
} Batom;

typedef struct {
    Batom lista[MAX_BATONS];
    int    num;
    float  tempoSurgir;             /* s até a próxima tentativa de surgir um */
    float tempoGuarda;              /* s até o próximo guarda no canal da fábrica */
} Batons;

extern Batons batons;

/* O que a máquina de estados precisa saber, reunido para ser testado sem mundo */
typedef struct {
    float distancia;                /* horizontal, do batom ao jogador */
    int   jogadorPertoDaAgua;       /* o jogador está a MARGEM_BOTE ou menos de uma coluna de água */
    int   naAgua;                   /* a coluna do batom tem água no NIVEL_AGUA */
    int   aguaPerto;                /* há água a DISTANCIA_TERRA_BATOM ou menos dele */
    int   ferido;                   /* acabou de levar um golpe */
    int   chegou;                   /* no retorno: já está na água */
    float tempoEmTerra, recarga;
} SituacaoBatom;

int   proximoEstadoBatom(int estado, const SituacaoBatom *s);
int   aguaPerto(float x, float z, int raio);
int   criaBatom(float x, float y, float z);
void  removeBatom(int i);
int   atualizaBatons(float dt);             /* 1 se o jogador morreu */
void  atacaBatom(int i);
void  fereBatom(int i, int dano, float ex, float ez);
void  desenhaBatom(const Batom *j);

#endif /* BATONS_H */
