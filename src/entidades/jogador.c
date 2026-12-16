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
    .balas = BALAS_PENTE,
    .barra = { PISTOLA, PICARETA, GRAMA, PEDRA, TRONCO, TOCHA, AGUA, VIDRO, PAPOULA },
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

/* RENASCER: o personagem volta ao início com a vida cheia, sem inimigos */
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
   a menos que ignora seja 1 (a explosão e a queda ignoram). causa é o que
   a tela de morte diz. Devolve 1 se a vida acabou: a tela de morte abriu
   (o jogo para até RENASCER) e os vetores de inimigos foram esvaziados,
   então quem chamou deve sair do laço. */
int feriJogador(int dano, int ignoraInvulnerabilidade, const char *causa)
{
    if (jogador.vida <= 0) return 1;        /* já morreu neste mesmo quadro */
    if (jogador.invulnerabilidade > 0.0f && !ignoraInvulnerabilidade) return 0;
    jogador.vida -= dano;
    jogador.invulnerabilidade = INVULNERAVEL_TEMPO;
    ui.tituloSujo = 1;
    s11_dano_jogador(jogador.vida <= 0);    /* um som por dano efetivo */
    if (jogador.vida <= 0) {
        jogador.vida = 0;
        jogador.causaMorte = causa;
        esvaziaInimigos();
        mostraTela(ESTADO_MORTO);
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* Dano de queda. O que conta é a ALTURA da queda, e não a velocidade */
/* do impacto: do ponto mais alto desde que os pés saíram do chão até */
/* onde eles pousaram. Assim o pulo no meio de uma queda não existe e */
/* a conta não depende da taxa de quadros. A água amortece: dentro    */
/* dela a medida recomeça a cada quadro.                              */
/* ------------------------------------------------------------------ */

int danoDeQueda(float altura)
{
    if (altura <= QUEDA_LIVRE) return 0;
    return (int)ceilf(altura - QUEDA_LIVRE - 0.01f);    /* a folga: 4 blocos são 4, não 4,0001 */
}

int atualizaQueda(int estavaNoChao)
{
    float y = jogador.corpo.y;
    int dano = 0;

    if (corpoNaAgua(&jogador.corpo)) {
        jogador.picoQueda = y;
        jogador.quedaProtegida = 0;
        return 0;
    }
    if (!jogador.corpo.noChao) {
        if (y > jogador.picoQueda) jogador.picoQueda = y;
        return 0;
    }
    if (!estavaNoChao && !jogador.quedaProtegida) dano = danoDeQueda(jogador.picoQueda - y);
    jogador.picoQueda = y;
    jogador.quedaProtegida = 0;
    if (dano <= 0) return 0;
    s11_queda();
    return feriJogador(dano, 1, "Caiu de muito alto");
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
/* com a distância andada (ver atualiza). De mãos vazias, tudo fica a  */
/* menos de 0.3 do eixo vertical, dentro da caixa de colisão em        */
/* qualquer giro; a mão com ferramenta passa disso, só no desenho.     */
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
    float direito = angulo + ANGULO_GOLPE * forcaDoGolpe();
    int ferramenta = ferramentaNaMao();

    if (ferramenta == PICARETA) direito += ANGULO_BRACO_FERRAMENTA;
    else if (ferramenta == PISTOLA)         /* aponta para onde se olha; o tiro dá um tranco */
        direito = 90.0f + camera.pitch + ANGULO_RECUO * forcaDoGolpe() - 50.0f * quantoFaltaRecarregar();

    glPushMatrix();
    glTranslatef(jogador.corpo.x, jogador.corpo.y, jogador.corpo.z);         /* pés, centro da caixa */
    glRotatef(-camera.yaw, 0.0f, 1.0f, 0.0f);                  /* frente do boneco = -z local */
    if (jogador.vida <= 0) {                /* atrás da tela de morte: caído de lado */
        glTranslatef(0.0f, LARGURA_TRONCO / 2.0f + LARGURA_BRACO, 0.0f);
        glRotatef(90.0f, 0.0f, 0.0f, 1.0f);
    }

    /* pernas (x negativo é a esquerda, x positivo a direita) */
    membro(-xPerna, quadril,  angulo, LARGURA_PERNA, CALCA, SAPATO, 0.1f);
    membro( xPerna, quadril, -angulo, LARGURA_PERNA, CALCA, SAPATO, 0.1f);

    /* tronco */
    caixa(CAMISA, -LARGURA_TRONCO / 2.0f, quadril, -meiaProf,
          LARGURA_TRONCO, COMPRIMENTO_MEMBRO, PROFUNDIDADE_CORPO);

    /* braços: manga curta e mão, em sentido oposto à perna do mesmo lado */
    membro(-xBraco, ombro, -angulo, LARGURA_BRACO, CAMISA, PELE, 0.45f);
    glPushMatrix();
    glTranslatef(xBraco, ombro, 0.0f);      /* o ombro direito: origem do braço e da ferramenta */
    if (ferramenta != VAZIO) glRotatef(-ABERTURA_BRACO, 0.0f, 1.0f, 0.0f);
    membro(0.0f, 0.0f, direito, LARGURA_BRACO, CAMISA, PELE, 0.45f);
    if (ferramenta != VAZIO) {              /* filha do braço: gira com ele */
        glRotatef(direito, 1.0f, 0.0f, 0.0f);
        glTranslatef(0.0f, 0.05f - COMPRIMENTO_MEMBRO, 0.0f);   /* até a mão */
        /* picareta: a ponta para cima; glock: o cano (-z) segue o braço (-y) */
        glRotatef(ferramenta == PICARETA ? -70.0f : -90.0f, 1.0f, 0.0f, 0.0f);
        if (ferramenta == PISTOLA)          /* o braço abre, mas o cano segue reto */
            glRotatef(ABERTURA_BRACO, 0.0f, 1.0f, 0.0f);
        glScalef(1.25f, 1.25f, 1.25f);                          /* para se ver de trás */
        desenhaFerramenta(ferramenta);
        if (ferramenta == PISTOLA) desenhaClarao();
    }
    glPopMatrix();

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
