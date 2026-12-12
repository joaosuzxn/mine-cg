/* Câmera: orientação do olhar, lente (projeção), tamanho da janela e a
   posição do olho em primeira e terceira pessoa. */
#ifndef CAMERA_H
#define CAMERA_H

extern float yaw, pitch;            /* orientação do olhar, em graus */
extern int   modoCamera;            /* PRIMEIRA_PESSOA ou TERCEIRA_PESSOA */

extern int   larguraJanela, alturaJanela;
extern int   projecaoOrtogonal;     /* 0 perspectiva, 1 ortográfica */
extern float campoDeVisao;          /* graus */

void aplicaProjecao(void);
void redimensiona(int largura, int altura);
void direcaoDoOlhar(float *dx, float *dy, float *dz);
void posicaoDoOlho(float *x, float *y, float *z);
void posicionaCamera(void);

#endif /* CAMERA_H */
