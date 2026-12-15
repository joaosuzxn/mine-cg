/* Jacarés: o inimigo do pântano. Espreita na água com só os olhos para fora,
   dá o bote em quem chega perto da margem e desiste quando o jogador sai. */
#ifndef JACARES_H
#define JACARES_H

#include "jogo.h"
#include "entidades/inimigos.h"

/* os estados da máquina do jacaré */
#define JACARE_ESPREITA 0           /* parado na água, só os olhos acima */
#define JACARE_BOTE     1           /* avança contra o jogador, de boca aberta */
#define JACARE_EM_TERRA 2           /* saiu da água atrás dele: lento, por pouco tempo */
#define JACARE_RETORNO  3           /* volta para a água, sem morder */

typedef struct {
    Inimigo base;                   /* corpo, vida, recuo e animação (primeiro campo) */
    int     estado;                 /* JACARE_* */
    float   tempoEmTerra;           /* s fora da água no estado EM_TERRA */
    float   recarga;                /* s até poder dar outro bote */
    float   bolhas;                 /* s até a próxima bolha na espreita */
    int     provocado;              /* 1 do golpe até o próximo quadro: o evento que tira a espreita */
    float   boca;                   /* 0 fechada, 1 aberta (suaviza a cada quadro) */
    int     origemX, origemZ;       /* a coluna de água onde surgiu */
} Jacare;

typedef struct {
    Jacare lista[MAX_JACARES];
    int    num;
    float  tempoSurgir;             /* s até a próxima tentativa de surgir um */
} Jacares;

extern Jacares jacares;

/* O que a máquina de estados precisa saber, reunido para ser testado sem mundo */
typedef struct {
    float distancia;                /* horizontal, do jacaré ao jogador */
    int   jogadorPertoDaAgua;       /* o jogador está a MARGEM_BOTE ou menos de uma coluna de água */
    int   naAgua;                   /* a coluna do jacaré tem água no NIVEL_AGUA */
    int   aguaPerto;                /* há água a DISTANCIA_TERRA_JACARE ou menos dele */
    int   ferido;                   /* acabou de levar um golpe */
    int   chegou;                   /* no retorno: já está na água */
    float tempoEmTerra, recarga;
} SituacaoJacare;

int   proximoEstadoJacare(int estado, const SituacaoJacare *s);
int   aguaPerto(float x, float z, int raio);
int   criaJacare(float x, float y, float z);
void  removeJacare(int i);
int   atualizaJacares(float dt);             /* 1 se o jogador morreu */
void  atacaJacare(int i);
void  fereJacare(int i, int dano, float ex, float ez);
void  desenhaJacare(const Jacare *j);

#endif /* JACARES_H */
