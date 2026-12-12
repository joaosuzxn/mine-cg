/* Céu: o relógio do dia (ângulo do sol), as cores do céu, da neblina e
   da luz a cada quadro, o domo com o sol e a lua, e ehNoite. */
#ifndef CEU_H
#define CEU_H

#include "jogo.h"

typedef struct { float r, g, b; } Cor;

extern float brilhoDoCeu;           /* 0,25 noite a 1 dia; escurece a água */
extern float anguloSol;             /* graus: 0 nasce, 90 meio-dia, 270 meia-noite */
extern float duracaoCiclo;          /* segundos por volta; a tecla T alterna com 20 */
extern Cor   corHorizonte, corZenite;   /* atualizadas a cada quadro */
extern GLuint texSol, texLua;

GLuint carregaAstro(const char *nome);  /* lê o PPM do sol ou da lua (magenta = transparente) */
void atualizaCeuELuz(void);         /* cores, luz e neblina do instante; depois do gluLookAt */
void desenhaDomo(void);
int  ehNoite(void);

#endif /* CEU_H */
