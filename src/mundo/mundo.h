/* Mundo: pedaços, acesso à matriz em coordenadas de MUNDO, alterações do
   jogador, árvores, nuvens, a casinha de vidro e o cenário fixo do início. */
#ifndef MUNDO_H
#define MUNDO_H

#include "jogo.h"

/* Um pedaço do mundo (semana 12): LADO_PEDACO x LADO_PEDACO colunas.
   A coluna x do mundo vai de px * LADO_PEDACO a px * LADO_PEDACO + 15. */
typedef struct {
    int ativo;                  /* 1 se esta entrada da tabela está em uso */
    int px, pz;                 /* índice do pedaço */
    unsigned char blocos[LADO_PEDACO][ALTURA_MUNDO][LADO_PEDACO];  /* [x][y][z] locais */
    GLuint listas;              /* 3 display lists: opacos, recorte e a  */
    int sujo;                   /* superfície da água; sujo = regravar   */
    unsigned char luz[LADO_PEDACO][ALTURA_MUNDO][LADO_PEDACO]; /* 0 a 14; LUZ_OPACO em célula opaca */
    int temLuz;                 /* há tocha no 3 x 3 em volta e luz vale */
    int luzSuja;                /* a luz precisa ser recalculada */
    unsigned char tochas[MAX_TOCHAS_PEDACO][3];  /* posições locais das tochas */
    int numTochas;
} Pedaco;

#define MAX_ALTERACOES 16384

/* Uma alteração do jogador, guardada à parte e reaplicada em geraPedaco */
typedef struct {
    int x, y, z;                /* posição no mundo */
    unsigned char tipo;         /* o que ficou ali (VAZIO se quebrou) */
} Alteracao;

typedef struct {
    Pedaco pedacos[MAX_PEDACOS];            /* a tabela dos pedaços ativos (ver mundo.c) */
    Pedaco *gerando;                        /* durante geraPedaco: onde gravar */
    Alteracao alteracoes[MAX_ALTERACOES];   /* o que o jogador mudou */
    int numAlteracoes;                      /* quantas estão em uso */
    unsigned int semente;                   /* semente do mundo (lida de argv em main) */
} Mundo;

extern Mundo mundo;

/* pedaços e acesso à matriz, sempre em coordenadas de MUNDO */
int  pedacoDe(int c);               /* índice do pedaço da coluna c */
int  localDe(int c);                /* posição de c dentro do pedaço, 0..15 */
Pedaco *pedacoEm(int px, int pz);   /* NULL se não está gerado */
int  dentroDoMundo(int x, int y, int z);
void colocaBloco(int tipo, int x, int y, int z);
int  blocoNoMundo(int x, int y, int z);

/* construção de cada pedaço e do mundo em volta do personagem */
void casinhaEm(int x, int z);       /* casinha de vidro com o canto em (x, z) */
void arvoreEm(int x, int z);
void cogumeloEm(int x, int z);
void nuvemEm(int x, int z, int largura, int fundo);
void geraPedaco(Pedaco *p, int px, int pz);
void atualizaPedacos(void);
void iniciaMundo(void);
void registraAlteracao(int x, int y, int z, int tipo);
int  topoDaColuna(int x, int z);    /* y do bloco mais alto, ou -1 */
void posicaoInicial(void);          /* põe o personagem no início, no chão */
void saltoDemonstracao(void);       /* tecla K: 4 pedaços à frente */

#endif /* MUNDO_H */
