/* Bloco: aparência de cada tipo (célula do atlas, cor, passada), faces
   visíveis e o desenho do cubo. */
#ifndef BLOCO_H
#define BLOCO_H

/* célula do atlas de cada face e suas coordenadas (s, t) */
int  celulaDaFace(int tipo, int face);
void coordenadasDaCelula(int celula, float *s0, float *t0, float *lado);

/* passada de cada tipo e faces que um vizinho esconde */
int  passadaDoBloco(int tipo);
int  blocoOpaco(int tipo);
int  ehPlanta(int tipo);     /* flores, capim, vitória-régia, cipó e taboa: em recorte, atravessáveis */
int  faceVisivel(int tipo, int vizinho);
int  facesVisiveis(int x, int y, int z);    /* soma de bits FACE_ */

/* desenho de um bloco */
void corDaFace(int tipo, float brilho, float tom);
int  tipoTexturizado(int tipo);                    /* textura (1) ou cor sólida (0) */
void estadoDoBloco(int tipo);                       /* material e textura */
void facesDoBloco(int tipo, float tom, int faces,
                  float ox, float oy, float oz);    /* só vértices */
void facesDaCerca(int ligacoes, float ox, float oy, float oz);  /* poste + travessas, só vértices */
void facesDaTocha(int tipo, float ox, float oy, float oz);   /* palito em pé ou na parede, só vértices */
void desenhaBloco(int tipo, float tom, int faces);  /* cubo de lado 1 na origem */
void blocoEm(int tipo, int x, int y, int z);

#endif /* BLOCO_H */
