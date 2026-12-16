#include "jogo.h"
#include "entidades/ferramentas.h"
#include "entidades/jogador.h"
#include "render/bloco.h"
#include "render/camera.h"
#include "render/render.h"

/* ================================================================== */
/* FERRAMENTAS                                                        */
/*                                                                    */
/* A picareta e a espada ocupam um espaço da barra como os blocos, mas */
/* não se colocam no mundo: elas mudam o que o botão esquerdo faz. A  */
/* picareta quebra pedra FATOR_PICARETA vezes mais rápido; a espada   */
/* tira DANO_ESPADA em vez de DANO_ATAQUE. As regras são funções puras */
/* (tempoDeQuebra, danoDoGolpe); o resto é a animação e o desenho.    */
/* ================================================================== */

int ehFerramenta(int tipo)
{
    return tipo == PICARETA || tipo == ESPADA;
}

int ferramentaNaMao(void)
{
    int item = jogador.barra[jogador.itemSelecionado];

    return ehFerramenta(item) ? item : VAZIO;
}

int ehDePedra(int tipo)
{
    return tipo == PEDRA || tipo == MINERIO_DIAMANTE || tipo == TERRACOTA || tipo == OBSIDIANA;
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
        case FOLHA: case FOLHA_PANTANO:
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
        default:                            /* terra, grama, areia, neve, argila */
            t = 0.4f; break;
    }
    if (ferramenta == PICARETA && ehDePedra(tipo)) t /= FATOR_PICARETA;
    return t;
}

int danoDoGolpe(int ferramenta)
{
    return ferramenta == ESPADA ? DANO_ESPADA : DANO_ATAQUE;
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
/* O desenho: caixas, como o boneco. A mão fica na origem e a ponta   */
/* vai para +y; a lâmina e a cabeça da picareta ficam no plano y-z,   */
/* o plano em que o braço balança.                                    */
/* ------------------------------------------------------------------ */

void desenhaFerramenta(int tipo)
{
    if (tipo == PICARETA) {
        caixa(COR_CABO,  -0.025f, -0.10f, -0.025f, 0.05f,  0.58f, 0.05f);
        caixa(COR_METAL, -0.035f,  0.44f, -0.15f,  0.07f,  0.09f, 0.30f);   /* a cabeça... */
        caixa(COR_METAL, -0.030f,  0.39f, -0.25f,  0.06f,  0.09f, 0.11f);   /* ...e as duas pontas, */
        caixa(COR_METAL, -0.030f,  0.39f,  0.14f,  0.06f,  0.09f, 0.11f);   /* mais baixas: o arco */
    } else if (tipo == ESPADA) {
        caixa(COR_CABO,  -0.025f, -0.10f, -0.025f, 0.05f,  0.16f, 0.05f);
        caixa(COR_CABO,  -0.035f,  0.05f, -0.11f,  0.07f,  0.05f, 0.22f);   /* a guarda */
        caixa(COR_METAL, -0.015f,  0.10f, -0.045f, 0.03f,  0.54f, 0.09f);   /* a lâmina */
        caixa(COR_METAL, -0.015f,  0.64f, -0.022f, 0.03f,  0.06f, 0.044f);  /* a ponta */
    }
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

    glTranslatef(0.42f - 0.16f * g, -0.40f + 0.06f * g + balanco, -0.80f - 0.10f * g);
    glRotatef(12.0f, 0.0f, 1.0f, 0.0f);             /* aponta um pouco para o centro */
    glRotatef(25.0f - 45.0f * g, 1.0f, 0.0f, 0.0f); /* o golpe desce o antebraço */
    caixa(CAMISA, -0.06f,  -0.06f,   0.10f, 0.12f, 0.12f, 0.50f);
    caixa(PELE,   -0.055f, -0.055f, -0.12f, 0.11f, 0.11f, 0.22f);
    if (ferramentaNaMao() != VAZIO) {
        glTranslatef(0.0f, 0.0f, -0.07f);
        glRotatef(-40.0f, 1.0f, 0.0f, 0.0f);        /* a ponta para cima e para a frente */
        desenhaFerramenta(ferramentaNaMao());
    }

    glEnable(GL_FOG);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_TEXTURE_2D);
    glColor3f(1.0f, 1.0f, 1.0f);
}
