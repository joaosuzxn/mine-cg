/* Câmera: orientação do olhar, lente (projeção), tamanho da janela e a
   posição do olho em primeira e terceira pessoa. */
#ifndef CAMERA_H
#define CAMERA_H

/* A câmera numa struct só: orientação do olhar e lente. */
typedef struct {
    float yaw, pitch;       /* orientação do olhar, em graus */
    int   modo;             /* PRIMEIRA_PESSOA ou TERCEIRA_PESSOA */
    int   ortografica;      /* 0 perspectiva, 1 ortográfica (tecla P) */
    float campoDeVisao;     /* graus; alterado pela roda do mouse */
} Camera;

extern Camera camera;

extern int   larguraJanela, alturaJanela;

void aplicaProjecao(void);
void redimensiona(int largura, int altura);
void direcaoDoOlhar(float *dx, float *dy, float *dz);
void posicaoDoOlho(float *x, float *y, float *z);
void posicionaCamera(void);

#endif /* CAMERA_H */
