/* Ferramentas: a picareta e a espada, o tempo de quebra de cada bloco, o
   dano do golpe, a animação do braço e o desenho na mão. */
#ifndef FERRAMENTAS_H
#define FERRAMENTAS_H

#include "jogo.h"

int   ehFerramenta(int tipo);                       /* 1: PICARETA ou ESPADA, não se coloca no mundo */
int   ferramentaNaMao(void);                        /* a do espaço escolhido, ou VAZIO */
int   ehDePedra(int tipo);                          /* os blocos que a picareta acelera */
float tempoDeQuebra(int tipo, int ferramenta);      /* s segurando o botão; 0 = na hora */
int   danoDoGolpe(int ferramenta);

void  iniciaGolpe(void);                            /* o braço começa a balançar */
void  avancaGolpe(float dt);
float forcaDoGolpe(void);                           /* 0 parado, 1 no meio do golpe */

void  desenhaFerramenta(int tipo);                  /* cabo na origem, ponta para +y */
void  desenhaMaoPrimeiraPessoa(void);

#endif /* FERRAMENTAS_H */
