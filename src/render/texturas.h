/* Texturas: leitura de PPM, atlas, texturas da interface, texturas
   procedurais (tecla X) e os shaders GLSL da água, do fogo e do vento. */
#ifndef TEXTURAS_H
#define TEXTURAS_H

#include "jogo.h"

typedef struct {
    GLuint id;
    int largura;
    int altura;
} TexturaUI;

/* atlas: leitura do arquivo e envio à placa de vídeo */
unsigned char *lerPPM(const char *nome, int *l, int *a);
unsigned char *converteRGBA(const unsigned char *rgb, int l, int a);
void carregaAtlas(void);
TexturaUI carregaUmaTexturaUI(const char *nome);

/* texturas procedurais e shaders */
int  texturaDoBloco(int tipo);
void inicializaTexturas(void);
void inicializaShaders(void);
void desenhaAgua(void);
void desenhaFogo(void);

/* vento nas folhas e plantas: o shader e os dados que cada vértice leva */
void ligaVento(void);
void desligaVento(void);
void pesoDoVento(float peso, int corEmite);             /* deslocamento em blocos; 1: a cor é a luz das tochas */
void origemDoVento(float x, float y, float z);          /* somada ao vértice, dá a posição no mundo */

#endif /* TEXTURAS_H */
