#include "jogo.h"
#include "entidades/ferramentas.h"
#include "entidades/jogador.h"
#include "entidades/inimigos.h"
#include "mundo/mira.h"
#include "mundo/mundo.h"
#include "sistemas/audio.h"
#include "sistemas/particulas.h"
#include "render/bloco.h"
#include "render/camera.h"
#include "render/render.h"

/* ================================================================== */
/* FERRAMENTAS                                                        */
/*                                                                    */
/* A picareta e a glock ocupam um espaço da barra como os blocos, mas */
/* não se colocam no mundo: elas mudam o que o botão esquerdo faz. A  */
/* picareta quebra pedra FATOR_PICARETA vezes mais rápido; a glock    */
/* atira: cada clique é um raio de até ALCANCE_PISTOLA blocos que tira */
/* DANO_PISTOLA do primeiro inimigo. As regras são funções puras      */
/* (tempoDeQuebra, danoDoGolpe); o resto é a animação e o desenho.    */
/* ================================================================== */

int ehFerramenta(int tipo)
{
    return tipo == PICARETA || tipo == PISTOLA;
}

int ferramentaNaMao(void)
{
    int item = jogador.barra[jogador.itemSelecionado];

    return ehFerramenta(item) ? item : VAZIO;
}

int ehDePedra(int tipo)
{
    return tipo == PEDRA || tipo == MINERIO_DIAMANTE || tipo == TERRACOTA || tipo == OBSIDIANA ||
           tipo == MOEDOR || tipo == DOURADO;        /* metal: a picareta também serve */
}

/* Quantos segundos de botão apertado o bloco aguenta. Cada material tem a
   sua dureza; a picareta só ajuda nos de pedra. */
float tempoDeQuebra(int tipo, int ferramenta)
{
    float t;

    if (ehPlanta(tipo)) return 0.0f;
    switch (tipo) {
        case TOCHA: case TOCHA_NORTE: case TOCHA_SUL: case TOCHA_LESTE: case TOCHA_OESTE:
            return 0.0f;
        case FOLHA: case FOLHA_ROSA:
            t = 0.2f; break;
        case VIDRO: case NUVEM:
            t = 0.3f; break;
        case TRONCO: case CERCA: case CAULE_COGUMELO: case CHAPEU_COGUMELO:
            t = 0.8f; break;
        case PEDRA: case TERRACOTA:
            t = 1.6f; break;
        case MINERIO_DIAMANTE:
            t = 2.5f; break;
        case OBSIDIANA:
            t = 6.0f; break;
        case MOEDOR:                        /* 15 s na mão, 3 s com a picareta: dá tempo de os guardas virem */
            t = 15.0f; break;
        case DOURADO:
            t = 2.0f; break;
        case PLASTICO_ROSA: case BASTAO: case ESTEIRA:
            t = 0.8f; break;
        default:                            /* terra, grama, areia, neve, areia rosa */
            t = 0.4f; break;
    }
    if (ferramenta == PICARETA && ehDePedra(tipo)) t /= FATOR_PICARETA;
    return t;
}

int danoDoGolpe(int ferramenta)
{
    return ferramenta == PISTOLA ? DANO_PISTOLA : DANO_ATAQUE;
}

/* ------------------------------------------------------------------ */
/* A animação do golpe: jogador.golpe é o tempo que falta, de         */
/* TEMPO_GOLPE a 0. A força é meio seno desse tempo: sobe, chega a 1  */
/* no meio e volta a 0, sem tranco no começo nem no fim.              */
/* ------------------------------------------------------------------ */

void iniciaGolpe(void)
{
    jogador.golpe = TEMPO_GOLPE;
}

void avancaGolpe(float dt)
{
    jogador.golpe -= dt;
    if (jogador.golpe < 0.0f) jogador.golpe = 0.0f;
}

float forcaDoGolpe(void)
{
    return sinf(PI * (1.0f - jogador.golpe / TEMPO_GOLPE));
}

/* ------------------------------------------------------------------ */
/* O tiro. A bala é rápida demais para ser um objeto que voa, como a  */
/* flecha: é o mesmo raio da mira, só que mais comprido, resolvido na */
/* hora do clique. Acerta o inimigo mais próximo que não tenha um     */
/* bloco na frente. A água não é alvo do raio (blocoSelecionavel), e a */
/* planta é pulada: o percurso recomeça logo depois dela.             */
/* ------------------------------------------------------------------ */

void atira(void)
{
    float ox, oy, oz, dx, dy, dz, inicio, fim, melhor, rad;
    AlvoInimigo inimigo;
    Alvo bloco;

    if (jogador.recarga > 0.0f || jogador.cadencia > 0.0f) return;
    jogador.cadencia = CADENCIA_PISTOLA;
    if (--jogador.balas <= 0) {
        jogador.balas = 0;
        jogador.recarga = TEMPO_RECARGA;    /* sozinha, com o pente vazio */
        s11_recarga();
    }
    iniciaGolpe();
    s11_tiro();

    raioDaMira(&ox, &oy, &oz, &dx, &dy, &dz, &inicio, &fim);
    fim = ALCANCE_PISTOLA;
    while (percursoEmGrade(ox, oy, oz, dx, dy, dz, inicio, fim, &bloco) &&
           ehPlanta(blocoNoMundo(bloco.x, bloco.y, bloco.z)))
        inicio = bloco.distancia + 0.001f;

    /* faíscas à frente do cano, à direita e um pouco abaixo do olho */
    rad = camera.yaw * PI / 180.0f;
    emitir(S11_FAISCA, ox + dx + 0.25f * cosf(rad), oy + dy - 0.2f, oz + dz + 0.25f * sinf(rad),
           5, 1.0f, 0.57f, 0.12f);

    melhor = bloco.acertou ? bloco.distancia : INFINITO;
    inimigo = inimigoSobORaio(ox, oy, oz, dx, dy, dz, 0.0f, fim, &melhor);
    if (inimigo.indice >= 0)
        atacaAlvo(inimigo);
    else if (bloco.acertou)                 /* lascas onde a bala bateu, um pouco antes da face */
        s11_lasca(blocoNoMundo(bloco.x, bloco.y, bloco.z), 0, ox + dx * (bloco.distancia - 0.1f),
                  oy + dy * (bloco.distancia - 0.1f), oz + dz * (bloco.distancia - 0.1f));
}

void avancaPistola(float dt)
{
    if (jogador.cadencia > 0.0f) jogador.cadencia -= dt;
    if (jogador.recarga > 0.0f) {
        jogador.recarga -= dt;
        if (jogador.recarga <= 0.0f) {
            jogador.recarga = 0.0f;
            jogador.balas = BALAS_PENTE;
        }
    }
}

float quantoFaltaRecarregar(void)
{
    return sinf(PI * jogador.recarga / TEMPO_RECARGA);
}

/* ------------------------------------------------------------------ */
/* O desenho: caixas, como o boneco, com a mão na origem. A picareta  */
/* vai para +y, com a cabeça no plano y-z, o plano em que o braço     */
/* balança. A glock tem o cano para -z e a coronha para baixo.        */
/* ------------------------------------------------------------------ */

void desenhaFerramenta(int tipo)
{
    if (tipo == PICARETA) {
        caixa(COR_CABO,  -0.025f, -0.10f, -0.025f, 0.05f,  0.58f, 0.05f);
        caixa(COR_METAL, -0.035f,  0.44f, -0.15f,  0.07f,  0.09f, 0.30f);   /* a cabeça... */
        caixa(COR_METAL, -0.030f,  0.39f, -0.25f,  0.06f,  0.09f, 0.11f);   /* ...e as duas pontas, */
        caixa(COR_METAL, -0.030f,  0.39f,  0.14f,  0.06f,  0.09f, 0.11f);   /* mais baixas: o arco */
    } else if (tipo == PISTOLA) {
        caixa(COR_FERROLHO, -0.030f,  0.065f, -0.27f,  0.060f, 0.065f, 0.36f);  /* ferrolho */
        caixa(COR_POLIMERO, -0.027f,  0.025f, -0.25f,  0.054f, 0.042f, 0.32f);  /* armação */
        caixa(COR_FERROLHO, -0.012f,  0.082f, -0.278f, 0.024f, 0.024f, 0.01f);  /* a boca do cano */
        caixa(COR_METAL,    -0.006f,  0.130f, -0.25f,  0.012f, 0.014f, 0.02f);  /* massa de mira... */
        caixa(COR_METAL,    -0.022f,  0.130f,  0.05f,  0.012f, 0.014f, 0.02f);  /* ...e a alça, em dois */
        caixa(COR_METAL,     0.010f,  0.130f,  0.05f,  0.012f, 0.014f, 0.02f);
        caixa(COR_POLIMERO, -0.010f, -0.035f, -0.12f,  0.020f, 0.012f, 0.11f);  /* guarda-mato */
        caixa(COR_POLIMERO, -0.010f, -0.030f, -0.12f,  0.020f, 0.060f, 0.012f);
        caixa(COR_FERROLHO, -0.008f, -0.015f, -0.07f,  0.016f, 0.045f, 0.012f); /* gatilho */
        glPushMatrix();
        glRotatef(-14.0f, 1.0f, 0.0f, 0.0f);        /* a coronha, inclinada para trás */
        caixa(COR_POLIMERO, -0.028f, -0.160f, -0.025f, 0.056f, 0.200f, 0.095f);
        caixa(COR_FERROLHO, -0.030f, -0.175f, -0.030f, 0.060f, 0.018f, 0.105f); /* a base do pente */
        glPopMatrix();
    }
}

/* O clarão do tiro: dois planos cruzados na boca do cano, que somam luz. Usa
   a matriz da ferramenta, então é chamada logo depois de desenhaFerramenta. */
void desenhaClarao(void)
{
    int plano;

    if (jogador.golpe <= TEMPO_GOLPE - TEMPO_CLARAO) return;
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);
    glPushMatrix();
    glTranslatef(0.0f, 0.095f, -0.28f);
    for (plano = 0; plano < 2; plano++) {
        glRotatef(90.0f, 0.0f, 0.0f, 1.0f);
        glBegin(GL_TRIANGLE_FAN);           /* claro na boca, some nas pontas */
        glColor4f(1.0f, 0.95f, 0.60f, 1.0f);
        glVertex3f(0.0f, 0.0f, 0.0f);
        glColor4f(1.0f, 0.55f, 0.10f, 0.0f);
        glVertex3f(-0.10f, 0.0f, 0.02f);
        glVertex3f(-0.07f, 0.0f, -0.12f);
        glVertex3f( 0.00f, 0.0f, -0.24f);
        glVertex3f( 0.07f, 0.0f, -0.12f);
        glVertex3f( 0.10f, 0.0f, 0.02f);
        glEnd();
    }
    glPopMatrix();
    glPopAttrib();
}

/* ------------------------------------------------------------------ */
/* O braço em primeira pessoa. É desenhado no espaço da CÂMERA (matriz */
/* de modelo e visão = identidade), então fica parado no canto da tela */
/* qualquer que seja o olhar, com uma lente própria que o zoom não     */
/* muda. A profundidade é limpa antes: a mão nunca entra na parede em */
/* que o personagem encosta.                                          */
/* ------------------------------------------------------------------ */

void desenhaMaoPrimeiraPessoa(void)
{
    float g = forcaDoGolpe();
    int ferramenta = ferramentaNaMao();
    /* ao andar, a mão acompanha o passo de leve */
    float balanco = 0.015f * jogador.amplitudeCaminhada * sinf(jogador.faseCaminhada);

    glClear(GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluPerspective(60.0, (double)janela.largura / (double)janela.altura, 0.05, 10.0);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_FOG);

    if (ferramenta == PISTOLA) {
        float baixa = quantoFaltaRecarregar();      /* na troca do pente, a arma desce */

        glTranslatef(0.24f, -0.25f - 0.10f * baixa + balanco, -0.62f + 0.06f * g);
        glRotatef(3.0f, 0.0f, 1.0f, 0.0f);          /* o cano converge para a mira */
        glRotatef(ANGULO_RECUO * g - 30.0f * baixa, 1.0f, 0.0f, 0.0f);
        desenhaFerramenta(PISTOLA);
        desenhaClarao();
        glTranslatef(0.0f, -0.10f, 0.06f);          /* a mão fecha a coronha */
        glRotatef(20.0f, 1.0f, 0.0f, 0.0f);
        caixa(PELE,   -0.045f, -0.05f, -0.03f, 0.09f, 0.11f, 0.16f);
        caixa(CAMISA, -0.050f, -0.06f,  0.13f, 0.10f, 0.12f, 0.50f);
    } else {
        glTranslatef(0.42f - 0.16f * g, -0.40f + 0.06f * g + balanco, -0.80f - 0.10f * g);
        glRotatef(12.0f, 0.0f, 1.0f, 0.0f);             /* aponta um pouco para o centro */
        glRotatef(25.0f - 45.0f * g, 1.0f, 0.0f, 0.0f); /* o golpe desce o antebraço */
        caixa(CAMISA, -0.06f,  -0.06f,   0.10f, 0.12f, 0.12f, 0.50f);
        caixa(PELE,   -0.055f, -0.055f, -0.12f, 0.11f, 0.11f, 0.22f);
        if (ferramenta == PICARETA) {
            glTranslatef(0.0f, 0.0f, -0.07f);
            glRotatef(-40.0f, 1.0f, 0.0f, 0.0f);        /* a ponta para cima e para a frente */
            desenhaFerramenta(PICARETA);
        }
    }

    glEnable(GL_FOG);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_TEXTURE_2D);
    glColor3f(1.0f, 1.0f, 1.0f);
}
