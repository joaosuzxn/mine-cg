#include "jogo.h"
#include "mundo/mundo.h"
#include "mundo/corpo.h"
#include "entidades/jogador.h"
#include "entidades/ferramentas.h"
#include "render/camera.h"
#include "render/render.h"
#include "entidades/inimigos.h"
#include "interface/interface.h"
#include "sistemas/audio.h"

/* ================================================================== */
/* JOGADOR                                                            */
/*                                                                    */
/* O estado do personagem (posição, velocidade vertical, vida, barra  */
/* de itens e animação de caminhada), o movimento dele com colisão, o */
/* reaparecer e o desenho do boneco em terceira pessoa.               */
/* ================================================================== */


/* ------------------------------------------------------------------ */
/* Posição do personagem                                              */
/* jogador.corpo.y é a altura dos PÉS; os olhos ficam ALTURA_OLHOS    */
/* acima.                                                             */
/* Só moveJogador() a altera, sempre depois de testar a colisão.      */
/* ------------------------------------------------------------------ */

/* Física vertical (semana 9). A altura deixa de ser controlada por
   teclas: jogador.corpo.vy (blocos/s) muda com a gravidade e
   jogador.corpo.noChao diz se há um bloco sob os pés. Ambos são
   atualizados em moveJogador() e lidos em atualiza(). */

/* Valores iniciais: começa perto da casinha de vidro; a altura vem do
   terreno gerado (posicaoInicial, chamada em main). Vida cheia, sem
   invulnerabilidade, primeiro espaço da barra, nada recolhido, parado. */
Jogador jogador = {
    .corpo = { INICIO_X, 0.0f, INICIO_Z, 0.0f, LARGURA_JOGADOR, ALTURA_JOGADOR, 0 },
    .vida = VIDA_JOGADOR,
    .invulnerabilidade = 0.0f,
    .itemSelecionado = 0,
    .barra = { ESPADA, PICARETA, GRAMA, PEDRA, TRONCO, TOCHA, AGUA, VIDRO, PAPOULA },
    .faseCaminhada = 0.0f,
    .amplitudeCaminhada = 0.0f
};

/* A caixa do personagem */
int posicaoLivre(float x, float y, float z)
{
    return caixaLivre(x, y, z, LARGURA_JOGADOR, ALTURA_JOGADOR);
}

void moveJogador(float dx, float dy, float dz)
{
    int b = moveCorpo(&jogador.corpo, dx, dy, dz);

    jogador.corpo.noChao = (b & BLOQ_BAIXO) != 0;
    if (b & (BLOQ_BAIXO | BLOQ_CIMA))
        jogador.corpo.vy = 0.0f;                 /* pisou ou bateu a cabeça */
}

/* O personagem volta ao início com a vida cheia, e os inimigos somem */
void reapareceJogador(void)
{
    posicaoInicial();                       /* gera o início e põe no chão */
    jogador.vida = VIDA_JOGADOR;
    jogador.invulnerabilidade = 2.0f;
    jogador.kx = 0.0f;  jogador.kz = 0.0f;
    esvaziaInimigos();                      /* e as flechas, quando houver */
    ui.tituloSujo = 1;
}

/* Todo dano ao personagem passa por aqui. Invulnerável, não faz nada,
   a menos que ignora seja 1 (a explosão ignora). Devolve 1
   se a vida acabou: o personagem já reapareceu e os vetores de inimigos
   foram esvaziados, então quem chamou deve sair do laço. */
int feriJogador(int dano, int ignoraInvulnerabilidade)
{
    if (jogador.invulnerabilidade > 0.0f && !ignoraInvulnerabilidade) return 0;
    jogador.vida -= dano;
    jogador.invulnerabilidade = INVULNERAVEL_TEMPO;
    ui.tituloSujo = 1;
    s11_dano_jogador(jogador.vida <= 0);    /* um som por dano efetivo */
    if (jogador.vida <= 0) {
        reapareceJogador();
        return 1;
    }
    return 0;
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
    float angulo = BALANCO_MAXIMO * jogador.amplitudeCaminhada * sinf(jogador.faseCaminhada);
    /* o braço direito soma o golpe ao balanço e, com ferramenta, vai erguido */
    float direito = angulo + ANGULO_GOLPE * forcaDoGolpe() + (ferramentaNaMao() != VAZIO ? 20.0f : 0.0f);

    glPushMatrix();
    glTranslatef(jogador.corpo.x, jogador.corpo.y, jogador.corpo.z);         /* pés, centro da caixa */
    glRotatef(-camera.yaw, 0.0f, 1.0f, 0.0f);                  /* frente do boneco = -z local */

    /* pernas (x negativo é a esquerda, x positivo a direita) */
    membro(-xPerna, quadril,  angulo, LARGURA_PERNA, CALCA, SAPATO, 0.1f);
    membro( xPerna, quadril, -angulo, LARGURA_PERNA, CALCA, SAPATO, 0.1f);

    /* tronco */
    caixa(CAMISA, -LARGURA_TRONCO / 2.0f, quadril, -meiaProf,
          LARGURA_TRONCO, COMPRIMENTO_MEMBRO, PROFUNDIDADE_CORPO);

    /* braços: manga curta e mão, em sentido oposto à perna do mesmo lado */
    membro(-xBraco, ombro, -angulo, LARGURA_BRACO, CAMISA, PELE, 0.45f);
    membro( xBraco, ombro, direito, LARGURA_BRACO, CAMISA, PELE, 0.45f);
    if (ferramentaNaMao() != VAZIO) {       /* filha do braço: gira com ele, no ombro */
        glPushMatrix();
        glTranslatef(xBraco, ombro, 0.0f);
        glRotatef(direito, 1.0f, 0.0f, 0.0f);
        glTranslatef(0.0f, 0.05f - COMPRIMENTO_MEMBRO, 0.0f);   /* até a mão */
        glRotatef(-70.0f, 1.0f, 0.0f, 0.0f);                    /* a ponta para a frente */
        desenhaFerramenta(ferramentaNaMao());
        glPopMatrix();
    }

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
