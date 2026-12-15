/* Explosivos: o inimigo que persegue o jogador, acende o pavio quando chega
   perto e explode se ele não se afastar a tempo. */
#ifndef EXPLOSIVOS_H
#define EXPLOSIVOS_H

#include "jogo.h"
#include "entidades/inimigos.h"

typedef struct {
    Inimigo base;                   /* corpo, vida, recuo e animação (primeiro campo) */
    float   pavio;                  /* s de pavio aceso; explode ao chegar a TEMPO_PAVIO */
    int     aceso;                  /* 1 enquanto o pavio queima */
} Explosivo;

typedef struct {
    Explosivo lista[MAX_EXPLOSIVOS];
    int       num;
} Explosivos;

extern Explosivos explosivos;

int   criaExplosivo(float x, float y, float z);
int   atualizaExplosivos(float dt);          /* 1 se o jogador morreu */
void  removeExplosivo(int i);
void  atacaExplosivo(int i);
void  fereExplosivo(int i, int dano, float ex, float ez);
void  desenhaExplosivo(const Explosivo *e);
float avancaPavio(float pavio, int *aceso, float distancia, float dt);

#endif /* EXPLOSIVOS_H */
