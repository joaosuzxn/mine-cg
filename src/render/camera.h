/* Câmera: orientação do olhar, lente (projeção), tamanho da janela e a
   posição do olho em primeira e terceira pessoa. */
#ifndef CAMERA_H
#define CAMERA_H

#include "jogo.h"

/* A câmera numa struct só: orientação do olhar e lente. */
typedef struct {
    float yaw, pitch;       /* orientação do olhar, em graus */
    int   modo;             /* PRIMEIRA_PESSOA ou TERCEIRA_PESSOA */
    int   ortografica;      /* 0 perspectiva, 1 ortográfica (tecla P) */
    float campoDeVisao;     /* graus; alterado pela roda do mouse */
} Camera;

extern Camera camera;

/* A janela e o estado do cursor, que depende dela. */
typedef struct {
    int largura, altura;    /* atualizados em redimensiona() */
    int cursorCapturado;    /* 1 enquanto o mouse controla o olhar */
    int recentrar;          /* 1: o próximo evento só leva o cursor ao centro */
} Janela;

extern Janela janela;

void aplicaProjecao(void);
void redimensiona(int largura, int altura);
void direcaoDoOlhar(float *dx, float *dy, float *dz);
void posicaoDoOlho(float *x, float *y, float *z);
void posicionaCamera(void);
void alternaCamera(void);          /* primeira <-> terceira pessoa: V, F5 e o botão dos menus */

#endif /* CAMERA_H */
