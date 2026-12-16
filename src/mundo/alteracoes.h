/* Alterações do jogador: o que ele quebrou e colocou, guardado à parte
   do terreno e reaplicado a cada pedaço gerado. Busca por tabela de
   espalhamento e limite que recusa a edição em vez de perdê-la. */
#ifndef ALTERACOES_H
#define ALTERACOES_H

#include "jogo.h"

/* Uma alteração: a posição no mundo e o que ficou ali */
typedef struct {
    int x, y, z;                /* posição no mundo */
    unsigned char tipo;         /* o que ficou ali (VAZIO se quebrou) */
} Alteracao;

typedef struct {
    Alteracao lista[MAX_ALTERACOES];        /* na ordem em que surgiram */
    int       num;                          /* quantas estão em uso */
    int       tabela[TAM_TABELA_ALTERACOES];/* índice na lista + 1; 0 = vaga */
    int       cheio;                        /* 1 depois da primeira recusa (o título avisa) */
} Alteracoes;

extern Alteracoes alteracoes;

int  alteracaoCabe(int x, int y, int z);
int  alteracoesCabem(const int pos[][3], int n);   /* todas as n posições (x, y, z) de uma vez, ou nenhuma */
int  tipoAlterado(int x, int y, int z);            /* o que o registro diz que ficou ali; -1 se nunca mudou */
int  registraAlteracao(int x, int y, int z, int tipo);
void reaplicaAlteracoes(int px, int pz);

#endif /* ALTERACOES_H */
