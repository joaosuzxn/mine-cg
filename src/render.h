/* Desenho da cena: itens como imagem, plantas, o desenho de cada pedaço
   (display lists), as passadas opaca, de recorte e semitransparente, e as
   peças do boneco. */
#ifndef RENDER_H
#define RENDER_H

#include "jogo.h"
#include "mundo.h"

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
void desenhaPlanta(int x, int y, int z);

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
