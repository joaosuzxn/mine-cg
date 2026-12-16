/* Mira: o bloco e o inimigo sob o centro da tela (percurso em grade),
   o contorno do bloco e a edição do mundo (quebrar e colocar). */
#ifndef MIRA_H
#define MIRA_H

#include "jogo.h"
#include "entidades/inimigos.h"

typedef struct {
    int   acertou;                  /* 1 se há bloco dentro do alcance */
    int   x, y, z;                  /* célula sólida atingida (quebrar) */
    int   ax, ay, az;               /* célula vazia anterior (colocar) */
    float distancia;                /* do início do raio até a célula, em blocos */
} Alvo;

/* Estado da mira: o resultado do quadro corrente e o inimigo sob a mira. */
typedef struct {
    Alvo alvo;                      /* resultado do quadro corrente */
    AlvoInimigo inimigoMirado;      /* tipo e índice do inimigo sob a mira (indice -1 = nenhum) */
    /* a quebra em andamento (atualizaQuebra) */
    int   quebrando;                /* 1 enquanto o botão esquerdo está apertado */
    int   qx, qy, qz;               /* o bloco que está sendo quebrado */
    float progresso;                /* 0 inteiro, 1 quebrou */
    float proximaLasca;             /* s até o próximo som com lascas */
    float pausa;                    /* s até poder começar outro bloco */
} Mira;

extern Mira mira;

int  blocoSelecionavel(int tipo);
int  percursoEmGrade(float ox, float oy, float oz, float dx, float dy, float dz,
                     float inicio, float fim, Alvo *resultado);
void raioDaMira(float *ox, float *oy, float *oz, float *dx, float *dy, float *dz,
                float *inicio, float *fim);
void atualizaMira(void);
void desenhaContorno(void);
void atualizaQuebra(float dt);      /* depois de atualizaMira: o botão apertado gasta o bloco */
void desenhaRachaduras(void);
void soltaTochasSemApoio(int x, int y, int z);
void soltaPlantasSemApoio(int x, int y, int z);   /* flor, taboa, vitória-régia e cipós sem apoio somem */
int  tiraBloco(int x, int y, int z, int soltaItem);  /* 0 = registro cheio, nada mudou */
void quebraBloco(void);
void colocaBlocoMirado(void);
void cliqueEdicao(int botao);

#endif /* MIRA_H */
