/* Inimigos: os zumbis (estrutura, perseguição, desenho articulado e combate)
   e o coordenador dos três tipos (surgimento à noite, funções comuns, alvo). */
#ifndef INIMIGOS_H
#define INIMIGOS_H

#include "jogo.h"
#include "mundo/corpo.h"

typedef struct {
    Corpo corpo;                    /* pés (x, y, z) no centro da caixa */
    float kx, kz;                   /* velocidade do recuo, decai sozinha */
    float yaw;                      /* orientação, como a da câmera */
    float fase, amplitude;          /* animação das pernas */
    float ferido;                   /* s restantes de vermelho */
    int   vida;
} Inimigo;

typedef struct {
    Inimigo lista[MAX_INIMIGOS];
    int     num;
    float   tempoSurgir;            /* s até a próxima tentativa de surgir um */
    float   tempoSumir;             /* s até o próximo sumir de dia */
} Inimigos;

/* Quem está sob a mira: o tipo e o índice no vetor daquele tipo (-1 = ninguém). */
typedef struct { int tipo; int indice; } AlvoInimigo;

extern Inimigos inimigos;

int  raioContraCaixa(float ox, float oy, float oz, float dx, float dy, float dz,
                     const float minimo[3], const float maximo[3], float *entrada);
int  criaInimigo(float x, float y, float z);
void atualizaInimigo(Inimigo *e, float dt);
void atualizaInimigos(float dt);
void desenhaInimigo(const Inimigo *e);
void atacaInimigo(int i);
void fereInimigo(int i, int dano, float ex, float ez);

/* Base comum a todos os tipos (o primeiro campo de cada struct é um Inimigo) */
void passoDeInimigo(Inimigo *e, float mx, float mz, float velocidade, float dt);
void iniciaInimigo(Inimigo *e, float x, float y, float z, float largura, float altura, int vida);
int  golpeiaComEmpurrao(Inimigo *e, int dano, float ex, float ez);
void direcaoDoGolpeDoJogador(const Inimigo *e, float *dx, float *dz);
int  golpeiaInimigo(Inimigo *e, int dano, float dirX, float dirZ, float forca);
int  chaoParaSurgir(int x, int z, float largura, float altura);
int  tipoParaSurgir(int sorteio100, const int cheio[3]);

/* Coordenador: o resto do jogo fala com "os inimigos" por aqui */
int         numInimigosDoTipo(int tipo);
Inimigo    *inimigoDoTipo(int tipo, int i);
AlvoInimigo inimigoSobORaio(float ox, float oy, float oz, float dx, float dy, float dz,
                            float inicio, float fim, float *melhor);
void        atacaAlvo(AlvoInimigo a);
int         algumInimigoPreso(void);
void        desenhaInimigos(void);
void        esvaziaInimigos(void);

#endif /* INIMIGOS_H */
