/* Perfuminhos: os frasquinhos vivos da fábrica. Andam na esteira rumo ao
   moedor; quebrado o moedor, o da linha fica livre e segue o jogador. */
#ifndef PERFUMINHOS_H
#define PERFUMINHOS_H

#include "jogo.h"
#include "mundo/corpo.h"
#include "mundo/fabrica.h"

typedef struct {
    float pos;                      /* blocos andados na esteira, de 0 a FIM_DA_LINHA */
    float espera;                   /* s até o próximo sair da máquina */
} LinhaDaFabrica;

typedef struct {
    Corpo corpo;
    float yaw, fase;
    float pulo;                     /* s até o próximo pulinho */
} PerfuminhoLivre;

typedef struct {
    int             temFabrica;     /* há uma por perto: as linhas são dela */
    Fabrica         fabrica;
    LinhaDaFabrica  linhas[NUM_LINHAS];
    PerfuminhoLivre livres[MAX_LIVRES];
    int             numLivres;
    float           giro;           /* graus dos rolos dos moedores */
} Perfuminhos;

extern Perfuminhos perfuminhos;

int  avancaLinha(LinhaDaFabrica *l, float dt);      /* 1 se o perfuminho caiu no moedor agora */
void atualizaPerfuminhos(float dt);
void moedorQuebrado(int x, int y, int z);           /* o jogador acabou de quebrar este moedor */
void esvaziaPerfuminhos(void);
void desenhaPerfuminhos(void);

#endif /* PERFUMINHOS_H */
