/* Ferramentas: a picareta e a glock (tiro, pente e recarga), o tempo de quebra de cada bloco, o
   dano do golpe, a animação do braço e o desenho na mão. */
#ifndef FERRAMENTAS_H
#define FERRAMENTAS_H

#include "jogo.h"

int   ehFerramenta(int tipo);                       /* 1: PICARETA ou PISTOLA, não se coloca no mundo */
int   ferramentaNaMao(void);                        /* a do espaço escolhido, ou VAZIO */
int   ehDePedra(int tipo);                          /* os blocos que a picareta acelera */
float tempoDeQuebra(int tipo, int ferramenta);      /* s segurando o botão; 0 = na hora */
int   danoDoGolpe(int ferramenta);

void  iniciaGolpe(void);                            /* o braço começa a balançar */
void  avancaGolpe(float dt);
float forcaDoGolpe(void);                           /* 0 parado, 1 no meio do golpe */

void  atira(void);                                  /* um clique com a glock */
void  avancaPistola(float dt);                      /* cadência e recarga */
float quantoFaltaRecarregar(void);                  /* 0 pronta, 1 no meio da troca */

void  desenhaFerramenta(int tipo);                  /* picareta: ponta em +y; glock: cano em -z */
void  desenhaClarao(void);                          /* na boca do cano, logo depois do tiro */
void  desenhaMaoPrimeiraPessoa(void);

#endif /* FERRAMENTAS_H */
