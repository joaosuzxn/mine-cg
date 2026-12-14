/* luz.h — luz por bloco: a tocha emite 14 e a luz cai 1 por passo, barrada por bloco opaco */
#ifndef LUZ_H
#define LUZ_H

#include "jogo.h"
#include "mundo/mundo.h"

/* Grade de trabalho: o pedaço mais uma margem de LUZ_TOCHA blocos em x e z,
   porque toda tocha que pode alcançar o pedaço está dentro dela. */
#define LADO_GRADE (LADO_PEDACO + 2 * LUZ_TOCHA)

typedef struct {
    int x0, z0;     /* canto da grade, em coordenadas do mundo */
    unsigned char nivel[LADO_GRADE][ALTURA_MUNDO][LADO_GRADE];  /* LUZ_OPACO nas opacas, 0 no resto */
} GradeLuz;

typedef struct {
    GradeLuz grade;
    int fila[LADO_GRADE * ALTURA_MUNDO * LADO_GRADE];   /* cobre a grade inteira */
    int sementes[9 * MAX_TOCHAS_PEDACO][3];             /* 3 x 3 pedaços, até MAX_TOCHAS_PEDACO tochas cada */
    int ativa;          /* 1 só enquanto se grava (ou desenha) um pedaço com temLuz */
    int origem[3];      /* célula do mundo de um vértice = origem + floorf(posição passada) */
} Luz;

extern Luz luz;

void  inundaGrade(GradeLuz *g, const int sementes[][3], int n, int *fila);
float mediaDoCanto(int a, int b, int c, int d);
void  corDaLuz(float nivel, float rgb[3]);
void  calculaLuzDoPedaco(Pedaco *p);
void  sujaLuzEmVolta(int px, int pz);
void  atualizaLuz(void);
int   nivelDeLuz(int x, int y, int z);
int   nivelBrutoDeLuz(int x, int y, int z);

#endif /* LUZ_H */
