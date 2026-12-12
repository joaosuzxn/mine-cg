/* Jogador: posição e física vertical, vida, barra de itens, animação de
   caminhada, movimento com colisão, reaparecer e desenho do boneco. */
#ifndef JOGADOR_H
#define JOGADOR_H

#include "jogo.h"

/* Barra de itens da Semana 10. Os nove tipos são os blocos que o botão
   direito coloca; o número de cada espaço é quantos itens daquele tipo
   foram recolhidos (contagem[], da semana 9). */
#define NUM_ITENS 9
extern const int tiposItens[NUM_ITENS];
extern int itemSelecionado;
extern int contagem[NUM_TIPOS];    /* itens recolhidos, por tipo */

/* posição do personagem; jogadorY é a altura dos PÉS (ver COLISÃO) */
extern float jogadorX, jogadorY, jogadorZ;

extern float velocidadeY;           /* velocidade vertical, blocos/s */
extern int   jogadorNoChao;         /* 1 se está apoiado em um bloco */

extern int   vidaJogador;
extern float invulnerabilidade;     /* s restantes sem levar dano */

/* animação de caminhada, atualizada em atualiza() e usada pelo desenho
   do personagem */
extern float faseCaminhada;         /* radianos; avança com a distância */
extern float amplitudeCaminhada;    /* 0 parado, 1 andando */

int  posicaoLivre(float x, float y, float z);   /* a caixa do personagem */
void moveJogador(float dx, float dy, float dz);
void reapareceJogador(void);
void desenhaJogador(void);

#endif /* JOGADOR_H */
