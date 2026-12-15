/* Céu: o relógio do dia (ângulo do sol), as cores do céu, da neblina e
   da luz a cada quadro, o domo com o sol e a lua, e ehNoite. */
#ifndef CEU_H
#define CEU_H

#include "jogo.h"

typedef struct { float r, g, b; } Cor;

/* O estado do céu num lugar só: o relógio do dia, as cores que dele saem a cada
   quadro e as texturas dos astros. */
typedef struct {
    float  anguloSol;       /* graus: 0 nasce, 90 meio-dia, 270 meia-noite */
    float  duracaoCiclo;    /* segundos por volta; a tecla T alterna com 20 */
    float  brilho;          /* 0,25 noite a 1 dia; escurece a água */
    float  pantano;         /* 0 fora, 1 no pântano pleno; suavizado em atualizaJogo */
    Cor    horizonte, zenite;   /* atualizadas a cada quadro */
    GLuint texSol, texLua;
} Ceu;

extern Ceu ceu;

GLuint carregaAstro(const char *nome);  /* lê o PPM do sol ou da lua (magenta = transparente) */
float aproximaPantano(float atual, float alvo, float dt);  /* anda até o alvo, sem passar dele */
void atualizaCeuELuz(void);         /* cores, luz e neblina do instante; depois do gluLookAt */
void desenhaDomo(void);
int  ehNoite(void);

#endif /* CEU_H */
