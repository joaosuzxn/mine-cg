/* Jogador: posição e física vertical, vida, barra de itens, animação de
   caminhada, movimento com colisão, reaparecer e desenho do boneco. */
#ifndef JOGADOR_H
#define JOGADOR_H

#include "jogo.h"
#include "mundo/corpo.h"

/* Barra de itens da Semana 10. jogador.barra[] guarda os nove tipos: as
   ferramentas e os blocos que o botão direito coloca (o catálogo troca cada espaço); o
   número de cada espaço é quantos itens daquele tipo foram recolhidos
   (jogador.contagem[], da semana 9). */
#define NUM_ITENS 9

/* Tudo o que é do personagem numa instância só, jogador. */
typedef struct {
    /* o corpo: jogador.corpo.y é a altura dos PÉS (ver corpo.c); .vy, a
       velocidade vertical em blocos/s; .noChao, 1 se está apoiado em um bloco */
    Corpo corpo;
    int   vida;
    float kx, kz;                   /* empurrão (blocos/s) que decai; somado ao passo em atualizaJogo */
    float invulnerabilidade;        /* s restantes sem levar dano */
    float picoQueda;                /* a maior altura dos pés desde que saiu do chão */
    int   quedaProtegida;           /* 1 depois de um salto de posição: a próxima queda não fere */
    const char *causaMorte;         /* o texto da tela de morte */
    float golpe;                    /* s que faltam do balanço do braço (ferramentas.c) */
    int   balas;                    /* no pente da glock */
    float recarga;                  /* s que faltam da troca do pente; 0: pronta */
    float cadencia;                 /* s até poder atirar de novo */
    int   itemSelecionado;          /* espaço escolhido na barra */
    int   barra[NUM_ITENS];         /* o tipo de bloco de cada espaço */
    int   contagem[NUM_TIPOS];      /* itens recolhidos, por tipo */
    /* animação de caminhada, atualizada em atualiza() e usada pelo desenho
       do personagem */
    float faseCaminhada;            /* radianos; avança com a distância */
    float amplitudeCaminhada;       /* 0 parado, 1 andando */
} Jogador;

extern Jogador jogador;

int  posicaoLivre(float x, float y, float z);   /* a caixa do personagem */
void moveJogador(float dx, float dy, float dz);
void reapareceJogador(void);
int  feriJogador(int dano, int ignoraInvulnerabilidade, const char *causa);
int  danoDeQueda(float altura);
int  atualizaQueda(int estavaNoChao);   /* depois de moveJogador; 1 se a queda matou */
void desenhaJogador(void);

#endif /* JOGADOR_H */
