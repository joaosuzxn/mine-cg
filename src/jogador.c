#include "jogo.h"
#include "mundo.h"
#include "corpo.h"
#include "jogador.h"
#include "camera.h"
#include "render.h"
#include "inimigos.h"
#include "declaracoes.h"   /* tituloSujo */

/* ================================================================== */
/* JOGADOR                                                            */
/*                                                                    */
/* O estado do personagem (posição, velocidade vertical, vida, barra  */
/* de itens e animação de caminhada), o movimento dele com colisão, o */
/* reaparecer e o desenho do boneco em terceira pessoa.               */
/* ================================================================== */


/* ------------------------------------------------------------------ */
/* Barra de itens: os nove tipos que o botão direito coloca, o espaço */
/* escolhido e quantos itens de cada tipo foram recolhidos.           */
/* ------------------------------------------------------------------ */

const int tiposItens[NUM_ITENS] = {
    GRAMA, TERRA, PEDRA, TRONCO, FOLHA, AREIA, AGUA, NEVE, VIDRO
};
int itemSelecionado = 0;

int  contagem[NUM_TIPOS];

/* ------------------------------------------------------------------ */
/* Posição do personagem                                              */
/* jogadorY é a altura dos PÉS; os olhos ficam ALTURA_OLHOS acima.    */
/* Só moveJogador() a altera, sempre depois de testar a colisão.      */
/* ------------------------------------------------------------------ */

float jogadorX = INICIO_X;  /* começa perto da casinha de vidro; a */
float jogadorY = 0.0f;      /* altura vem do terreno gerado        */
float jogadorZ = INICIO_Z;  /* (posicaoInicial, chamada em main)   */

/* Física vertical (semana 9). A altura deixa de ser controlada por
   teclas: velocidadeY (blocos/s) muda com a gravidade e jogadorNoChao
   diz se há um bloco sob os pés. Ambos são atualizados em moveJogador()
   e lidos em atualiza(). */
float velocidadeY = 0.0f;
int   jogadorNoChao = 0;

/* Vida e dano (semana 9): a vida cheia e o tempo sem levar dano */
int     vidaJogador = VIDA_JOGADOR;
float   invulnerabilidade = 0.0f;

/* animação de caminhada, atualizada em atualiza() e usada no desenho */
float faseCaminhada = 0.0f;      /* radianos; avança com a distância andada */
float amplitudeCaminhada = 0.0f; /* 0 parado, 1 andando; suaviza o balanço */

/* A caixa do personagem */
int posicaoLivre(float x, float y, float z)
{
    return caixaLivre(x, y, z, LARGURA_JOGADOR, ALTURA_JOGADOR);
}

void moveJogador(float dx, float dy, float dz)
{
    int b = moveCaixa(&jogadorX, &jogadorY, &jogadorZ,
                      LARGURA_JOGADOR, ALTURA_JOGADOR, dx, dy, dz);

    jogadorNoChao = (b & BLOQ_BAIXO) != 0;
    if (b & (BLOQ_BAIXO | BLOQ_CIMA))
        velocidadeY = 0.0f;                 /* pisou ou bateu a cabeça */
}

/* O personagem volta ao início com a vida cheia, e os inimigos somem */
void reapareceJogador(void)
{
    posicaoInicial();                       /* gera o início e põe no chão */
    vidaJogador = VIDA_JOGADOR;
    invulnerabilidade = 2.0f;
    numInimigos = 0;
    tituloSujo = 1;
}

/* ------------------------------------------------------------------ */
/* Personagem, desenhado só em terceira pessoa, como modelo           */
/* hierárquico. O corpo é levado aos pés do jogador e girado por      */
/* -yaw, para a frente local (-z) coincidir com a do olhar. Cada      */
/* braço e perna é desenhado pendurado abaixo da origem, girado ali e */
/* só então levado à articulação, para girar em torno do ombro ou do  */
/* quadril.                                                           */
/*                                                                    */
/* O balanço é BALANCO_MAXIMO x amplitude x sen(fase); a fase avança  */
/* com a distância andada (ver atualiza). Tudo fica a menos de 0.3 do */
/* eixo vertical, dentro da caixa de colisão em qualquer giro.        */
/* ------------------------------------------------------------------ */

void desenhaJogador(void)
{
    float quadril = COMPRIMENTO_MEMBRO;                 /* altura das articulações */
    float ombro   = 2.0f * COMPRIMENTO_MEMBRO;
    float meiaProf = PROFUNDIDADE_CORPO / 2.0f;
    float meiaCabeca = LADO_CABECA / 2.0f;
    float xPerna = LARGURA_PERNA / 2.0f;                /* centro de cada perna */
    float xBraco = (LARGURA_TRONCO + LARGURA_BRACO) / 2.0f;
    float angulo = BALANCO_MAXIMO * amplitudeCaminhada * sinf(faseCaminhada);

    glPushMatrix();
    glTranslatef(jogadorX, jogadorY, jogadorZ);         /* pés, centro da caixa */
    glRotatef(-yaw, 0.0f, 1.0f, 0.0f);                  /* frente do boneco = -z local */

    /* pernas (x negativo é a esquerda, x positivo a direita) */
    membro(-xPerna, quadril,  angulo, LARGURA_PERNA, CALCA, SAPATO, 0.1f);
    membro( xPerna, quadril, -angulo, LARGURA_PERNA, CALCA, SAPATO, 0.1f);

    /* tronco */
    caixa(CAMISA, -LARGURA_TRONCO / 2.0f, quadril, -meiaProf,
          LARGURA_TRONCO, COMPRIMENTO_MEMBRO, PROFUNDIDADE_CORPO);

    /* braços: manga curta e mão, em sentido oposto à perna do mesmo lado */
    membro(-xBraco, ombro, -angulo, LARGURA_BRACO, CAMISA, PELE, 0.45f);
    membro( xBraco, ombro,  angulo, LARGURA_BRACO, CAMISA, PELE, 0.45f);

    /* cabeça, de ombro até ombro + LADO_CABECA (perto de ALTURA_JOGADOR) */
    caixa(PELE, -meiaCabeca, ombro, -meiaCabeca,
          LADO_CABECA, LADO_CABECA, LADO_CABECA);

    /* cabelo: casca 0.01 maior dos lados, em cima e atrás, da altura dos
       olhos para cima; a frente dela fica dentro da cabeça, atrás do rosto */
    caixa(CABELO, -meiaCabeca - 0.01f, ombro + 0.15f, -meiaCabeca + 0.01f,
          LADO_CABECA + 0.02f, LADO_CABECA - 0.14f, LADO_CABECA);

    /* franja: faixa de cabelo no alto da testa */
    caixa(CABELO, -meiaCabeca, ombro + LADO_CABECA - 0.05f, -meiaCabeca - 0.01f,
          LADO_CABECA, 0.05f, 0.01f);

    /* olhos, na altura ALTURA_OLHOS: branco por fora, íris por dentro */
    caixa(OLHO_BRANCO, -0.14f, ALTURA_OLHOS - 0.03f, -meiaCabeca - 0.01f,
          0.1f, 0.05f, 0.01f);
    caixa(OLHO_BRANCO,  0.04f, ALTURA_OLHOS - 0.03f, -meiaCabeca - 0.01f,
          0.1f, 0.05f, 0.01f);
    caixa(OLHO, -0.09f, ALTURA_OLHOS - 0.03f, -meiaCabeca - 0.015f,
          0.05f, 0.05f, 0.01f);
    caixa(OLHO,  0.04f, ALTURA_OLHOS - 0.03f, -meiaCabeca - 0.015f,
          0.05f, 0.05f, 0.01f);

    glPopMatrix();
}
