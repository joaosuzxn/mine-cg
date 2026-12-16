/* Desenho da cena: itens como imagem, plantas, o desenho de cada pedaço
   (display lists), as passadas opaca, de recorte e semitransparente, e as
   peças do boneco. */
#ifndef RENDER_H
#define RENDER_H

#include "jogo.h"
#include "mundo/mundo.h"

/* Estado do desenho: texturas, shaders GLSL e a emissão da demonstração. */
typedef struct {
    GLuint atlas;                   /* objeto de textura do atlas */
    GLuint texturasBlocos[NUM_TIPOS]; /* texturas procedurais, uma por tipo de bloco */
    int    usaTexturasProcedurais;  /* tecla X; 0: atlas */
    GLuint programaAgua, programaFogo;          /* 0 sem shaders */
    GLint  tempoAguaLoc, tempoFogoLoc, luzAguaLoc, pantanoAguaLoc;  /* uniforms; -1 sem shaders */
    GLuint programaFolhas;          /* vento nas folhas e plantas; 0: ficam paradas */
    GLint  tempoFolhasLoc, pontualFolhasLoc;
    int    shadersDisponiveis;      /* 1 se a água e o fogo compilaram */
    int    emissaoDemo;             /* tecla E: o cubo da demonstração emite luz */
} Render;

extern Render render;

/* um bloco semitransparente (vidro, ou água sem shader) da lista ordenada */
typedef struct {
    int x, y, z;                    /* posição do bloco na matriz */
    float distancia;                /* ao olho, ao quadrado */
} BlocoTransparente;
#define MAX_TRANSPARENTES (MAX_PEDACOS * LADO_PEDACO * ALTURA_MUNDO * LADO_PEDACO)

/* tipos de entrada na fila única dos semitransparentes */
#define FILA_BLOCO     0
#define FILA_PARTICULA 1
#define FILA_FOGUEIRA  2

/* itens como imagem e plantas */
void desenhaBillboard(float meiaLargura, float base, float topo,
                      int texturizado, float s0, float t0, float lado);
void desenhaItem(int celula);
void desenhaPlanta(int tipo, int x, int y, int z);   /* qualquer tipo de ehPlanta */

/* desenho por pedaço: a superfície da água e as três display lists */
void superficieAguaDoPedaco(Pedaco *p);
void gravaListas(Pedaco *p);        /* só com USA_LISTAS */

/* regravar o desenho na próxima vez que o pedaço for desenhado */
void sujaPedacoEVizinhos(int px, int pz);
void sujaTodosOsPedacos(void);

/* a cena em três passadas (ver desenha, em main.c) */
void desenhaOpacos(void);           /* passadas 1 (opacos) e 2 (recorte) */
int  listaTransparentes(float olhoX, float olhoY, float olhoZ,
                        BlocoTransparente *lista);
void desenhaTransparentes(void);    /* passada 3 (vidro, água, partículas, fogo) */

/* peças do boneco de desenhaJogador */
void caixa(int tipo, float x, float y, float z,
           float largura, float altura, float profundidade);
void membro(float x, float y, float angulo, float largura,
            int tipoCima, int tipoBaixo, float alturaBaixo);

#endif /* RENDER_H */
