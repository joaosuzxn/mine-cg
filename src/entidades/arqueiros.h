/* Arqueiros: o esqueleto que mantém distância, recua se o jogador chega
   perto e atira flechas quando enxerga o jogador. */
#ifndef ARQUEIROS_H
#define ARQUEIROS_H

#include "jogo.h"
#include "entidades/inimigos.h"

typedef struct {
    Inimigo base;                   /* corpo, vida, recuo e animação (primeiro campo) */
    float   recarga;                /* s até poder atirar de novo */
    float   olhar;                  /* s até o próximo teste de linha de visada */
    int     veJogador;              /* resultado do último teste */
} Arqueiro;

typedef struct {
    Arqueiro lista[MAX_ARQUEIROS];
    int      num;
} Arqueiros;

extern Arqueiros arqueiros;

int  criaArqueiro(float x, float y, float z);
void removeArqueiro(int i);
int  atualizaArqueiros(float dt);            /* 1 se o jogador morreu */
void atacaArqueiro(int i);
void fereArqueiro(int i, int dano, float ex, float ez);
void desenhaArqueiro(const Arqueiro *a);
int  movimentoDoArqueiro(float distancia);   /* +1 aproxima, -1 recua, 0 fica */

#endif /* ARQUEIROS_H */
