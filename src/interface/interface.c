#include "jogo.h"
#include "mundo/geracao.h"
#include "mundo/mundo.h"
#include "mundo/alteracoes.h"
#include "render/bloco.h"
#include "render/texturas.h"
#include "entidades/jogador.h"
#include "entidades/ferramentas.h"
#include "mundo/mira.h"
#include "render/camera.h"
#include "render/ceu.h"
#include "render/iluminacao.h"
#include "render/render.h"
#include "interface/interface.h"
#include "sistemas/entrada.h"
#include "sistemas/objetivo.h"

/* ================================================================== */
/* MENU                                                               */
/*                                                                    */
/* Menu de pausa, como o do Minecraft: ESC abre e fecha, o jogo para de */
/* se mover, o cursor fica livre e a tela mostra as instruções de     */
/* movimentação por cima da cena escurecida. Com o menu aberto, Q sai do */
/* jogo.                                                              */
/* ================================================================== */


/* Estado da interface (declarado em interface.h). As três texturas do menu
   começam zeradas e são preenchidas por carregaTexturasUI. */
Interface ui = {
    .estado = ESTADO_MENU_PRINCIPAL,
    .botaoSelecionado = 0,
    .fpsExibido = 0,
    .tituloSujo = 1,        /* o primeiro quadro já refaz o título */
};

/* Lê os três elementos gráficos do menu (logo, subtítulo, versão) */
void carregaTexturasUI(void)
{
    ui.logo = carregaUmaTexturaUI("assets/ui/ui_logo.ppm");
    ui.subtitulo = carregaUmaTexturaUI("assets/ui/ui_subtitulo.ppm");
    ui.versao = carregaUmaTexturaUI("assets/ui/ui_versao.ppm");
}

void abreMenu(void)
{
    if (ui.estado == ESTADO_JOGANDO) {
        ui.estado = ESTADO_PAUSADO;
        ui.botaoSelecionado = 0;
        liberaCursor();
    }
}

void fechaMenu(void)
{
    EstadoJogo estadoAnterior = ui.estado;
    ui.estado = ESTADO_JOGANDO;
    capturaCursor();
#if DEMO_UI_PAUSE_CLOCK
    /* O menu principal não deve gerar um arremesso ao iniciar. O defeito
       demonstrado vale somente para o retorno de uma pausa. */
    if (estadoAnterior != ESTADO_PAUSADO)
        entrada.ultimoTempo = glutGet(GLUT_ELAPSED_TIME);
#else
    (void)estadoAnterior;
    entrada.ultimoTempo = glutGet(GLUT_ELAPSED_TIME);
#endif
}

void mostraTela(EstadoJogo estado)
{
    ui.estado = estado;
    ui.botaoSelecionado = 0;
    mira.quebrando = 0;
    liberaCursor();
}

void alternaMenu(void)
{
    if (ui.estado == ESTADO_JOGANDO) abreMenu();
    else if (ui.estado == ESTADO_PAUSADO) fechaMenu();
}

/* ------------------------------------------------------------------ */
/* Texto                                                              */
/* As fontes da GLUT (glutBitmapCharacter) usam a codificação         */
/* Latin-1: um byte por letra, e as letras acentuadas do português    */
/* têm códigos de 192 a 255. Este arquivo, como o resto do código,    */
/* está em UTF-8, em que essas mesmas letras ocupam DOIS bytes (por   */
/* exemplo, "ç" é 0xC3 0xA7). Enviados direto para a GLUT, os dois    */
/* bytes virariam dois símbolos estranhos.                            */
/* proximoCaractere() lê um caractere UTF-8 e devolve o código        */
/* Latin-1 dele. Nos dois bytes 110xxxxx 10yyyyyy, os bits xxxxx e    */
/* yyyyyy juntos formam o código: (b1 & 0x1F) << 6 | (b2 & 0x3F).     */
/* Caracteres fora do Latin-1 (como as setas) viram '?', por isso o   */
/* menu escreve "seta para cima" em vez do símbolo.                   */
/* ------------------------------------------------------------------ */

#define FONTE       GLUT_BITMAP_HELVETICA_18
#define FONTE_TITULO GLUT_BITMAP_TIMES_ROMAN_24

static int proximoCaractere(const char **texto)
{
    unsigned char b1 = (unsigned char)**texto;
    (*texto)++;

    if (b1 < 0x80) return b1;                       /* ASCII: 1 byte */

    if ((b1 & 0xE0) == 0xC0 && **texto) {           /* 2 bytes */
        unsigned char b2 = (unsigned char)**texto;
        int codigo = ((b1 & 0x1F) << 6) | (b2 & 0x3F);
        (*texto)++;
        return codigo <= 0xFF ? codigo : '?';
    }

    while ((**texto & 0xC0) == 0x80) (*texto)++;    /* pula o resto */
    return '?';
}

/* largura do texto na tela, em pixels */
static int larguraTexto(void *fonte, const char *texto)
{
    int largura = 0;
    while (*texto)
        largura += glutBitmapWidth(fonte, proximoCaractere(&texto));
    return largura;
}

/* escreve com o início da linha de base em (x, y), em pixels */
static void escreve(void *fonte, float x, float y, const char *texto)
{
    glRasterPos2f(x, y);
    while (*texto)
        glutBitmapCharacter(fonte, proximoCaractere(&texto));
}

/* o mesmo, com uma sombra preta de 1 pixel: lê-se até sobre céu claro e areia */
static void escreveComSombra(void *fonte, float x, float y, const char *texto,
                             float r, float g, float b)
{
    glColor3f(0.0f, 0.0f, 0.0f);
    escreve(fonte, x + 1.0f, y - 1.0f, texto);
    glColor3f(r, g, b);
    escreve(fonte, x, y, texto);
}

/* um retângulo preenchido, em pixels */
static void retangulo(float x0, float y0, float x1, float y1)
{
    glBegin(GL_QUADS);
    glVertex2f(x0, y0); glVertex2f(x1, y0);
    glVertex2f(x1, y1); glVertex2f(x0, y1);
    glEnd();
}

/* ------------------------------------------------------------------ */
/* Interface 2D: esta e a unica passada que usa coordenadas em pixels. */
/* As duas matrizes sao guardadas para a camera 3D nao deslocar a UI.  */
/* ------------------------------------------------------------------ */

void iniciaInterface(void)
{
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    /* Mantem uma unidade em x/y igual a um pixel, mas deixa profundidade
       suficiente para os mini-cubos da barra usarem o Z-buffer. */
    glOrtho(0, janela.largura, 0, janela.altura, -200.0, 200.0);
    glMatrixMode(GL_MODELVIEW);
#if DEMO_UI_MATRIX_ONLY
    /* Defeito intencional para a demonstração: a matriz de modelo e visão
       continua contendo o gluLookAt da câmera. */
#else
    glPushMatrix();
    glLoadIdentity();
#endif

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glDisable(GL_TEXTURE_2D);
}

void terminaInterface(void)
{
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glEnable(GL_TEXTURE_2D);
    /* Os elementos da UI usam texturas próprias. A cena 3D do próximo
       quadro deve voltar a encontrar o atlas ligado ao estado corrente. */
    glBindTexture(GL_TEXTURE_2D, render.atlas);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);                  /* a cena 3D usa luz e neblina */
    glEnable(GL_FOG);
#if DEMO_UI_MATRIX_ONLY
    /* A matriz MODELVIEW não foi empilhada neste modo didático. */
#else
    glPopMatrix();
#endif
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

static void desenhaTextoCentralizado(void *fonte, float x, float y,
                                     const char *texto)
{
    escreve(fonte, x - larguraTexto(fonte, texto) / 2.0f, y, texto);
}

static void desenhaImagemUI(const TexturaUI *imagem,
                            float x, float y, float largura, float altura)
{
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, imagem->id);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

    glBegin(GL_QUADS);
    /* O PPM é lido de cima para baixo; as coordenadas verticais são
       invertidas para a imagem aparecer na orientação original. */
    glTexCoord2f(0.0f, 1.0f); glVertex2f(x, y);
    glTexCoord2f(1.0f, 1.0f); glVertex2f(x + largura, y);
    glTexCoord2f(1.0f, 0.0f); glVertex2f(x + largura, y + altura);
    glTexCoord2f(0.0f, 0.0f); glVertex2f(x, y + altura);
    glEnd();

    glDisable(GL_BLEND);
    glDisable(GL_TEXTURE_2D);
}

static float larguraLimitada(float larguraOriginal, float larguraMaxima,
                             float margem)
{
    float disponivel = janela.largura - 2.0f * margem;
    if (disponivel < 1.0f) disponivel = 1.0f;
    return larguraOriginal < larguraMaxima
        ? (larguraOriginal < disponivel ? larguraOriginal : disponivel)
        : (larguraMaxima < disponivel ? larguraMaxima : disponivel);
}

static void desenhaIdentidadeMenuPrincipal(void)
{
    float larguraLogo = larguraLimitada((float)ui.logo.largura,
                                         760.0f, 40.0f);
    float alturaLogo = larguraLogo * ui.logo.altura / ui.logo.largura;
    float xLogo = (janela.largura - larguraLogo) / 2.0f;
    float yLogo = janela.altura - 28.0f - alturaLogo;

    float larguraSubtitulo = larguraLimitada((float)ui.subtitulo.largura,
                                              380.0f, 40.0f);
    float alturaSubtitulo = larguraSubtitulo * ui.subtitulo.altura /
                            ui.subtitulo.largura;
    float xSubtitulo = (janela.largura - larguraSubtitulo) / 2.0f;
    float ySubtitulo = yLogo - alturaSubtitulo + 8.0f;

    float larguraVersao = larguraLimitada((float)ui.versao.largura,
                                           150.0f, 20.0f);
    float alturaVersao = larguraVersao * ui.versao.altura /
                         ui.versao.largura;

    desenhaImagemUI(&ui.logo, xLogo, yLogo, larguraLogo, alturaLogo);
    desenhaImagemUI(&ui.subtitulo, xSubtitulo, ySubtitulo,
                    larguraSubtitulo, alturaSubtitulo);
    desenhaImagemUI(&ui.versao, 20.0f, 20.0f,
                    larguraVersao, alturaVersao);
}

int numeroBotoesTela(void)
{
    if (ui.estado == ESTADO_MENU_PRINCIPAL) return 3;
    if (ui.estado == ESTADO_PAUSADO) return 4;
    if (ui.estado == ESTADO_MORTO)   return 2;
    if (ui.estado == ESTADO_VITORIA) return 3;
    return 0; /* instrucoes: retorno pelo teclado */
}

void acionaBotaoTela(int indice)
{
    if (ui.estado == ESTADO_MENU_PRINCIPAL) {
        if (indice == 0) fechaMenu();
        else if (indice == 1) alternaCamera();      /* fica no menu: o texto do botão muda */
        else exit(0);
    } else if (ui.estado == ESTADO_PAUSADO) {
        if (indice == 0) fechaMenu();
        else if (indice == 1) alternaCamera();
        else if (indice == 2) {
            ui.estado = ESTADO_INSTRUCOES;
            ui.botaoSelecionado = 0;
        } else exit(0);
    } else if (ui.estado == ESTADO_MORTO) {
        if (indice != 0) exit(0);
        reapareceJogador();
        fechaMenu();
    } else if (ui.estado == ESTADO_VITORIA) {
        if (indice == 2) exit(0);
        if (indice == 1) {                  /* NOVA PARTIDA: o mundo fica como está */
            reiniciaObjetivo();
            reapareceJogador();
        }
        fechaMenu();
    } else if (ui.estado == ESTADO_INSTRUCOES) {
        ui.estado = ESTADO_PAUSADO;
        ui.botaoSelecionado = 0;
    }
}

static void limitesBotao(int indice, float *x0, float *y0,
                         float *x1, float *y1)
{
    float centroY;

    if (numeroBotoesTela() == 4)
        centroY = janela.altura * (0.52f - 0.13f * indice);
    else if (numeroBotoesTela() == 3)
        centroY = janela.altura * (indice == 0 ? 0.42f :
                                  indice == 1 ? 0.29f : 0.16f);
    else if (numeroBotoesTela() == 1)
        centroY = janela.altura * 0.16f;
    else
        centroY = janela.altura * (indice == 0 ? 0.38f : 0.25f);

    *x0 = (janela.largura - 300.0f) / 2.0f;
    *x1 = *x0 + 300.0f;
    *y0 = centroY - 36.0f;
    *y1 = centroY + 36.0f;
}

/* O GLUT conta o y do mouse a partir do topo e a interface desenha a
   partir de baixo: a conversão fica aqui para os botões e o catálogo
   usarem a mesma (com DEMO_UI_RAW_MOUSE_Y, o y fica como veio). */
static int alturaDaTela(int y)
{
#if DEMO_UI_RAW_MOUSE_Y
    return y;
#else
    return janela.altura - y;
#endif
}

int pontoNoBotao(int x, int y, int indice)
{
    float x0, y0, x1, y1;
    limitesBotao(indice, &x0, &y0, &x1, &y1);
    y = alturaDaTela(y);
    return x >= x0 && x <= x1 && y >= y0 && y <= y1;
}

static void desenhaBotao(int indice, const char *texto)
{
    float x0, y0, x1, y1;
    limitesBotao(indice, &x0, &y0, &x1, &y1);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(indice == ui.botaoSelecionado ? 0.10f : 0.06f,
              indice == ui.botaoSelecionado ? 0.65f : 0.18f,
              indice == ui.botaoSelecionado ? 0.95f : 0.25f, 0.95f);
    retangulo(x0, y0, x1, y1);
    glDisable(GL_BLEND);

    glColor3f(1.0f, 1.0f, 1.0f);
    desenhaTextoCentralizado(FONTE_TITULO, (x0 + x1) / 2.0f, y0 + 23.0f, texto);
}

/* A imagem da planta num espaço 2D, com os vazados da cor-chave */
static void desenhaIconePlanta(int tipo, float x, float y, float lado)
{
    float s0, t0, l, m = lado * 0.14f;

    coordenadasDaCelula(tipo == PLANTA ? CEL_FOLHA : celulaDaFace(tipo, FACE_TOPO), &s0, &t0, &l);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, render.atlas);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glBegin(GL_QUADS);
    glTexCoord2f(s0,     t0 + l); glVertex2f(x + m,        y + m);
    glTexCoord2f(s0 + l, t0 + l); glVertex2f(x + lado - m, y + m);
    glTexCoord2f(s0 + l, t0);     glVertex2f(x + lado - m, y + lado - m);
    glTexCoord2f(s0,     t0);     glVertex2f(x + m,        y + lado - m);
    glEnd();
    glDisable(GL_BLEND);
}

static void desenhaIconeFerramenta(int tipo, float x, float y, float lado);

/* Desenha um bloco real, reduzido e girado, dentro de um slot 2D. O
   centro e a posicao continuam em pixels; apenas a aparencia do item
   usa a geometria 3D ja existente. */
static void desenhaIconeBloco3D(int tipo, float x, float y, float lado)
{
    float tamanho = lado * 0.429f; /* aumento de 10% sobre a escala atual */

    if (ehFerramenta(tipo)) {
        desenhaIconeFerramenta(tipo, x, y, lado);
        return;
    }
    if (ehPlanta(tipo)) {           /* planta não é cubo: a célula dela, de frente */
        desenhaIconePlanta(tipo, x, y, lado);
        return;
    }

    glPushMatrix();
    glTranslatef(x + lado / 2.0f, y + lado / 2.0f, 0.0f);
    glRotatef(28.0f, 1.0f, 0.0f, 0.0f);
    glRotatef(-42.0f, 0.0f, 1.0f, 0.0f);
    glScalef(tamanho, tamanho, tamanho);
    glTranslatef(-0.5f, -0.5f, -0.5f);

    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, render.atlas);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    desenhaBloco(tipo, 1.0f, TODAS_FACES);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glPopMatrix();
}

/* A ferramenta num espaço 2D: o modelo 3D da mão, inclinado */
static void desenhaIconeFerramenta(int tipo, float x, float y, float lado)
{
    glClear(GL_DEPTH_BUFFER_BIT);
    glPushMatrix();
    glTranslatef(x + lado / 2.0f, y + lado / 2.0f, 0.0f);
    if (tipo == PISTOLA) {
        glRotatef(8.0f, 0.0f, 0.0f, 1.0f);
        glRotatef(70.0f, 0.0f, 1.0f, 0.0f);     /* de perfil, com o cano para a esquerda */
        glScalef(lado * 1.9f, lado * 1.9f, lado * 1.9f);
        glTranslatef(0.0f, 0.02f, 0.08f);
    } else {
        glRotatef(-42.0f, 0.0f, 0.0f, 1.0f);
        glRotatef(65.0f, 0.0f, 1.0f, 0.0f);     /* o plano y-z dela fica quase de frente */
        glScalef(lado * 1.1f, lado * 1.1f, lado * 1.1f);
        glTranslatef(0.0f, -0.22f, 0.0f);
    }
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    desenhaFerramenta(tipo);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glPopMatrix();
}

#define LADO_ESPACO_BARRA 58.0f     /* lado de cada espaço da barra, em pixels */

/* Canto inferior esquerdo e tamanho do painel da barra de itens. Os
   corações da vida usam a mesma conta, para ficarem logo acima dela. */
static void limitesBarraItens(float *x0, float *y0, float *largura, float *altura)
{
    float espaco = 6.0f;
    *largura = NUM_ITENS * LADO_ESPACO_BARRA + (NUM_ITENS - 1) * espaco + 24.0f;
    *altura  = LADO_ESPACO_BARRA + 24.0f;
#if DEMO_UI_FIXED_BAR
    /* Defeito intencional: a barra fica presa à posição da janela inicial. */
    *x0 = DEMO_UI_FIXED_BAR_X;
#else
    *x0 = (janela.largura - *largura) / 2.0f;
#endif
    *y0 = 18.0f;
}

static void desenhaBarraItens(void)
{
    float lado = LADO_ESPACO_BARRA, espaco = 6.0f;
    float largura, alturaPainel, x0, y0;
    int i;

    limitesBarraItens(&x0, &y0, &largura, &alturaPainel);

    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.02f, 0.02f, 0.03f, 0.80f);
    retangulo(x0, y0, x0 + largura, y0 + alturaPainel);
    glDisable(GL_BLEND);

    /* Limpa somente a profundidade para os cubos da interface nao serem
       escondidos pela cena 3D ja desenhada. */
    glClear(GL_DEPTH_BUFFER_BIT);

    for (i = 0; i < NUM_ITENS; i++) {
        float x = x0 + 12.0f + i * (lado + espaco);
        glColor3f(i == jogador.itemSelecionado ? 1.0f : 0.35f,
                  i == jogador.itemSelecionado ? 0.85f : 0.35f,
                  i == jogador.itemSelecionado ? 0.20f : 0.35f);
        retangulo(x - 2.0f, y0 + 10.0f, x + lado + 2.0f, y0 + lado + 14.0f);
        desenhaIconeBloco3D(jogador.barra[i], x, y0 + 12.0f, lado);
        glDisable(GL_TEXTURE_2D);
        if (jogador.barra[i] == PICARETA) continue;     /* não se conta */
        { char quantidade[16];
          /* na glock, o número é o de balas no pente */
          sprintf(quantidade, "%d", jogador.barra[i] == PISTOLA ? jogador.balas
                                                              : jogador.contagem[jogador.barra[i]]);
          float textoX = x + lado - larguraTexto(FONTE, quantidade) - 3.0f;
          float textoY = y0 + 15.0f;
          /* sombra preta deslocada para destacar o numero */
          glColor3f(0.0f, 0.0f, 0.0f);
          escreve(FONTE, textoX + 1.0f, textoY - 1.0f, quantidade);
          glColor3f(1.0f, 1.0f, 1.0f);
          escreve(FONTE, textoX, textoY, quantidade); }
    }
}

/* ------------------------------------------------------------------ */
/* Catálogo de blocos (tecla C): o mundo congela ao fundo, escurecido  */
/* como na pausa, e uma grade mostra o que cabe na barra. Clicar       */
/* num bloco o põe no espaço escolhido da barra; clicar num espaço da  */
/* barra escolhe aquele espaço. Tudo é recalculado da janela a cada    */
/* quadro, então centraliza sozinho ao redimensionar.                  */
/* ------------------------------------------------------------------ */

#define NUM_CATALOGO      30
#define COLUNAS_CATALOGO  8
#define LADO_CELULA       74.0f
#define ESPACO_CELULA     10.0f

static const int tiposCatalogo[NUM_CATALOGO] = {
    GRAMA, TERRA, PEDRA, TRONCO, FOLHA,
    AREIA, AGUA, NEVE, VIDRO, MINERIO_DIAMANTE,
    TERRACOTA, OBSIDIANA, CHAPEU_COGUMELO, CAULE_COGUMELO, CERCA,
    TOCHA, GRAMA_ROSA, FOLHA_ROSA, AREIA_ROSA, PETALAS,
    FITA, PINCEL, PAPOULA, MARGARIDA, CAPIM, PLASTICO_ROSA, DOURADO, BASTAO,
    PICARETA, PISTOLA
};

/* última posição do mouse, como o GLUT deu (y do topo); -1: ainda não veio */
static int mouseX = -1, mouseY = -1;

/* canto inferior esquerdo da célula i (em pixels, y de baixo) */
static void limitesCelula(int i, float *x0, float *y0)
{
    int linhas = (NUM_CATALOGO + COLUNAS_CATALOGO - 1) / COLUNAS_CATALOGO;
    float larguraGrade = COLUNAS_CATALOGO * LADO_CELULA + (COLUNAS_CATALOGO - 1) * ESPACO_CELULA;
    float alturaGrade = linhas * LADO_CELULA + (linhas - 1) * ESPACO_CELULA;
    float topo = janela.altura * 0.5f + alturaGrade / 2.0f + 30.0f;
    int linha = i / COLUNAS_CATALOGO, coluna = i % COLUNAS_CATALOGO;

    *x0 = (janela.largura - larguraGrade) / 2.0f + coluna * (LADO_CELULA + ESPACO_CELULA);
    *y0 = topo - LADO_CELULA - linha * (LADO_CELULA + ESPACO_CELULA);
}

/* índice na lista do catálogo da célula sob o ponto, ou -1; o y já vem
   com a altura invertida (de baixo para cima) */
static int blocoDoCatalogoEm(int x, int y)
{
    int i;
    for (i = 0; i < NUM_CATALOGO; i++) {
        float x0, y0;
        limitesCelula(i, &x0, &y0);
        if (x >= x0 && x <= x0 + LADO_CELULA && y >= y0 && y <= y0 + LADO_CELULA)
            return i;
    }
    return -1;
}

/* espaço da barra sob o ponto (y de baixo), ou -1 */
static int espacoDaBarraEm(int x, int y)
{
    float x0, y0, largura, altura;
    int i;

    limitesBarraItens(&x0, &y0, &largura, &altura);
    for (i = 0; i < NUM_ITENS; i++) {
        float xi = x0 + 12.0f + i * (LADO_ESPACO_BARRA + 6.0f);
        if (x >= xi - 2.0f && x <= xi + LADO_ESPACO_BARRA + 2.0f &&
            y >= y0 + 10.0f && y <= y0 + LADO_ESPACO_BARRA + 14.0f)
            return i;
    }
    return -1;
}

void abreCatalogo(void)
{
    if (demo.ativa) return;     /* a demonstração de iluminação (tecla I) usa a tela */
    if (ui.estado == ESTADO_JOGANDO) {
        ui.estado = ESTADO_CATALOGO;
        liberaCursor();
    }
}

void cliqueCatalogo(int x, int y)
{
    int bloco, espaco;

    y = alturaDaTela(y);
    bloco = blocoDoCatalogoEm(x, y);
    if (bloco >= 0) {
        jogador.barra[jogador.itemSelecionado] = tiposCatalogo[bloco];
        ui.tituloSujo = 1;
        return;
    }
    espaco = espacoDaBarraEm(x, y);
    if (espaco >= 0) {
        jogador.itemSelecionado = espaco;
        ui.tituloSujo = 1;
    }
}

static void desenhaCatalogo(void)
{
    int sobre = blocoDoCatalogoEm(mouseX, alturaDaTela(mouseY));
    float xPrimeira, yPrimeira;
    int i;

    /* o título fica acima da primeira linha da grade, qualquer que seja
       o número de linhas */
    limitesCelula(0, &xPrimeira, &yPrimeira);
    glColor3f(1.0f, 0.86f, 0.30f);
    desenhaTextoCentralizado(FONTE_TITULO, janela.largura / 2.0f,
                             yPrimeira + LADO_CELULA + ESPACO_CELULA + 30.0f,
                             "Catalogo");

    glDisable(GL_TEXTURE_2D);
    for (i = 0; i < NUM_CATALOGO; i++) {
        float x0, y0;
        limitesCelula(i, &x0, &y0);
        if (i == sobre) glColor3f(1.0f, 0.85f, 0.20f);
        else            glColor3f(0.35f, 0.35f, 0.35f);
        retangulo(x0 - 2.0f, y0 - 2.0f, x0 + LADO_CELULA + 2.0f, y0 + LADO_CELULA + 2.0f);
        glColor3f(0.08f, 0.08f, 0.10f);
        retangulo(x0, y0, x0 + LADO_CELULA, y0 + LADO_CELULA);
    }

    /* limpa só a profundidade: os cubinhos não podem ser escondidos pela cena */
    glClear(GL_DEPTH_BUFFER_BIT);
    for (i = 0; i < NUM_CATALOGO; i++) {
        float x0, y0;
        limitesCelula(i, &x0, &y0);
        desenhaIconeBloco3D(tiposCatalogo[i], x0, y0, LADO_CELULA);
    }

    if (sobre >= 0) {
        float xUltima, yUltima;
        /* a última célula está na última linha: só o y dela interessa,
           para pôr o nome logo abaixo da grade */
        limitesCelula(NUM_CATALOGO - 1, &xUltima, &yUltima);
        glDisable(GL_TEXTURE_2D);
        glColor3f(1.0f, 1.0f, 1.0f);
        desenhaTextoCentralizado(FONTE, janela.largura / 2.0f, yUltima - 28.0f,
                                 nomeDoTipo(tiposCatalogo[sobre]));
    }

    desenhaBarraItens();
    glDisable(GL_TEXTURE_2D);
    glColor3f(0.82f, 0.82f, 0.86f);
    desenhaTextoCentralizado(FONTE, janela.largura / 2.0f, janela.altura * 0.035f + 100.0f,
                             "Clique num bloco para colocar no espaco escolhido. C ou ESC fecha");
}

/* ------------------------------------------------------------------ */
/* Corações da vida, como no Minecraft: dez corações logo acima da    */
/* barra, à esquerda, cada um valendo 2 pontos de VIDA_JOGADOR (20).  */
/* Com vida ímpar, o último aparece pela metade. Cada coração é um    */
/* desenho de 9 x 8 pixels, feito de quadradinhos (retangulo), com    */
/* contorno, preenchimento e um brilho:                               */
/*   K contorno   R vermelho   W brilho   . transparente              */
/* A linha 0 é a de cima. Logo depois de um dano, o contorno pisca   */
/* em branco (jogador.invulnerabilidade).                             */
/* ------------------------------------------------------------------ */

static const char *desenhoCoracao[8] = {
    ".KK...KK.",
    "KRRK.KRRK",
    "KRWRKRRRK",
    "KRRRRRRRK",
    ".KRRRRRK.",
    "..KRRRK..",
    "...KRK...",
    "....K....",
};

#define PIXEL_CORACAO 2.5f          /* tamanho de cada quadradinho, em pixels */

/* cheio: 2, meio: 1, vazio: 0; (x, y) é o canto inferior esquerdo */
static void desenhaCoracao(float x, float y, int cheio, int pisca)
{
    int linha, coluna;

    for (linha = 0; linha < 8; linha++)
        for (coluna = 0; coluna < 9; coluna++) {
            char c = desenhoCoracao[linha][coluna];
            float px = x + coluna * PIXEL_CORACAO;
            float py = y + (7 - linha) * PIXEL_CORACAO;   /* linha 0 fica em cima */
            int preenchido = cheio == 2 || (cheio == 1 && coluna <= 4);

            if (c == '.') continue;
            if (c == 'K') {
                if (pisca) glColor3f(1.0f, 1.0f, 1.0f);
                else       glColor3f(0.0f, 0.0f, 0.0f);
            } else if (!preenchido) {
                glColor3f(0.22f, 0.22f, 0.22f);           /* parte vazia */
            } else if (c == 'W') {
                glColor3f(1.0f, 0.75f, 0.75f);            /* brilho */
            } else {
                glColor3f(0.85f, 0.08f, 0.08f);
            }
            retangulo(px, py, px + PIXEL_CORACAO, py + PIXEL_CORACAO);
        }
}

static void desenhaCoracoes(void)
{
    float x0, y0, largura, altura;
    int pisca = jogador.invulnerabilidade > 0.0f && (int)(jogador.invulnerabilidade * 8.0f) % 2 == 0;
    int i;

    limitesBarraItens(&x0, &y0, &largura, &altura);
    glDisable(GL_TEXTURE_2D);

    for (i = 0; i < VIDA_JOGADOR / 2; i++) {
        int resto = jogador.vida - 2 * i;              /* vida que sobra para este */
        int cheio = resto >= 2 ? 2 : (resto == 1 ? 1 : 0);
        desenhaCoracao(x0 + 4.0f + i * 10.0f * PIXEL_CORACAO,
                       y0 + altura + 6.0f, cheio, pisca);
    }
}

static void desenhaInstrucoes(void)
{
    static const char *linhas[][2] = {
        { "W / A / S / D",          "andar" },
        { "R (segurando)",          "correr" },
        { "Espaco",                 "pular" },
        { "Mouse / setas",          "olhar ao redor" },
        { "Botao esquerdo",         "segurar: quebrar / atacar / atirar (glock)" },
        { "Botao direito",          "colocar o bloco da barra" },
        { "1 a 9 / roda",           "escolher o espaco da barra" },
        { "Tab",                    "liberar ou capturar o cursor" },
        { "V ou F5",                "alternar primeira/terceira pessoa" },
        { "P",                      "alternar perspectiva/ortografica" },
        { "+ / -",                  "aproximar ou afastar" },
        { "N / T",                  "dia ou noite / ciclo rapido" },
        { "O",                      "sol ou lampada pontual" },
        { "X",                      "atlas ou texturas procedurais" },
        { "I",                      "demonstracao de iluminacao" },
        { "  1 2 3 / F G / E",      "  luz / sombreamento / emissao" },
        { "K / H",                  "4 pedacos a frente / voltar ao inicio" },
        { "C",                      "catalogo de blocos (monta a barra)" },
        { "ESC",                    "abrir pausa ou voltar" },
        { "Q (menu)",               "sair do jogo" }
    };
    int i;
    float painelY = 78.0f;
    float painelW = janela.largura < 868 ? janela.largura - 48.0f : 820.0f;
    float painelX = (janela.largura - painelW) / 2.0f;
    float painelH = janela.altura - 120.0f;

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.03f, 0.05f, 0.08f, 0.94f);
    retangulo(painelX, painelY, painelX + painelW, painelY + painelH);
    glDisable(GL_BLEND);

    glColor3f(1.0f, 0.86f, 0.30f);
    desenhaTextoCentralizado(FONTE_TITULO, janela.largura / 2.0f,
                             painelY + painelH - 42.0f, "INSTRUÇÕES");

    for (i = 0; i < (int)(sizeof(linhas) / sizeof(linhas[0])); i++) {
        float y = painelY + painelH - 88.0f - i * 26.0f;
        glColor3f(1.0f, 0.86f, 0.30f);
        escreve(FONTE, painelX + 28.0f, y, linhas[i][0]);
        glColor3f(0.92f, 0.92f, 0.92f);
        escreve(FONTE, painelX + 220.0f, y, linhas[i][1]);
    }

}

static void desenhaInformacoes(void)
{
    char texto[192];
    /* semana 12: a semente e o pedaço do personagem, para acompanhar a
       conversão mundo -> pedaço nas demonstrações */
    sprintf(texto, "FPS: %d   Vida: %d   %s   Posicao: (%.2f, %.2f, %.2f)"
                   "   Pedaco: (%d, %d)   Semente: %u",
            ui.fpsExibido, jogador.vida, ehNoite() ? "Noite" : "Dia",
            jogador.corpo.x, jogador.corpo.y, jogador.corpo.z,
            pedacoDe((int)floorf(jogador.corpo.x)), pedacoDe((int)floorf(jogador.corpo.z)),
            mundo.semente);
    glDisable(GL_TEXTURE_2D);
    glColor3f(1.0f, 1.0f, 1.0f);
    escreveComSombra(FONTE, 14.0f, janela.altura - 28.0f, texto, 1.0f, 1.0f, 1.0f);
}

/* O placar do objetivo, sob a linha de informações, e a bússola: uma seta
   que gira com o olhar e aponta a fábrica mais próxima, com a distância. */
static void desenhaObjetivo(void)
{
    char texto[96];
    float y = janela.altura - 56.0f;

    glDisable(GL_TEXTURE_2D);
    if (objetivo.cumprido) {
        escreveComSombra(FONTE, 14.0f, y, "Objetivo cumprido!", 0.45f, 1.0f, 0.45f);
        if (objetivo.festa > 0.0f)
            escreveComSombra(FONTE_TITULO,
                             (janela.largura - larguraTexto(FONTE_TITULO, "OBJETIVO CUMPRIDO!")) / 2.0f,
                             janela.altura * 0.70f, "OBJETIVO CUMPRIDO!", 1.0f, 0.86f, 0.30f);
        return;
    }

    sprintf(texto, "Objetivo: salvar os perfuminhos do moedor  %d / %d", objetivo.resgates, META_RESGATES);
    escreveComSombra(FONTE, 14.0f, y, texto, 1.0f, 0.86f, 0.30f);

    if (objetivo.naFabrica) {
        escreveComSombra(FONTE, 14.0f, y - 26.0f, "Quebre os moedores com a picareta (segure o botão). Cuidado com o canal!",
                         1.0f, 1.0f, 1.0f);
    } else if (objetivo.achouFabrica) {
        float dx = objetivo.alvoX - jogador.corpo.x, dz = objetivo.alvoZ - jogador.corpo.z;

        sprintf(texto, "Fábrica a %d blocos", (int)sqrtf(dx * dx + dz * dz));
        escreveComSombra(FONTE, 46.0f, y - 26.0f, texto, 1.0f, 1.0f, 1.0f);
        glPushMatrix();
        glTranslatef(27.0f, y - 20.0f, 0.0f);
        glRotatef(-rumoDoAlvo(dx, dz, camera.yaw), 0.0f, 0.0f, 1.0f);   /* 0 = para cima = em frente */
        glColor3f(0.45f, 1.0f, 0.45f);
        glBegin(GL_TRIANGLES);
        glVertex2f(0.0f, 12.0f);  glVertex2f(-8.0f, -9.0f);  glVertex2f(0.0f, -4.0f);
        glVertex2f(0.0f, 12.0f);  glVertex2f(0.0f, -4.0f);   glVertex2f(8.0f, -9.0f);
        glEnd();
        glPopMatrix();
    }
}

/* Morte e vitória: título, uma linha que explica e os botões */
static void desenhaTelaFinal(void)
{
    char texto[96];
    float cx = janela.largura / 2.0f;

    if (ui.estado == ESTADO_MORTO) {
        glColor3f(1.0f, 0.35f, 0.30f);
        desenhaTextoCentralizado(FONTE_TITULO, cx, janela.altura * 0.72f, "VOCÊ MORREU");
        glColor3f(0.92f, 0.92f, 0.92f);
        desenhaTextoCentralizado(FONTE, cx, janela.altura * 0.64f,
                                 jogador.causaMorte ? jogador.causaMorte : "");
        sprintf(texto, "Perfuminhos salvos: %d / %d (a contagem continua)", objetivo.resgates, META_RESGATES);
        desenhaTextoCentralizado(FONTE, cx, janela.altura * 0.58f, texto);
        desenhaBotao(0, "RENASCER");
        desenhaBotao(1, "SAIR");
    } else {
        glColor3f(1.0f, 0.86f, 0.30f);
        desenhaTextoCentralizado(FONTE_TITULO, cx, janela.altura * 0.72f, "VITÓRIA!");
        glColor3f(0.92f, 0.92f, 0.92f);
        desenhaTextoCentralizado(FONTE, cx, janela.altura * 0.64f, "Os perfuminhos estão a salvo!");
        sprintf(texto, "Tempo: %d min %02d s   Perdidos no moedor: %d",
                (int)objetivo.tempo / 60, (int)objetivo.tempo % 60, objetivo.perdidos);
        desenhaTextoCentralizado(FONTE, cx, janela.altura * 0.58f, texto);
        desenhaBotao(0, "CONTINUAR");
        desenhaBotao(1, "NOVA PARTIDA");
        desenhaBotao(2, "SAIR");
    }
}

void movimentoInterface(int x, int y)
{
    mouseX = x;                             /* o destaque do catálogo lê daqui */
    mouseY = y;
    if (ui.estado == ESTADO_CATALOGO) glutPostRedisplay();
    if (ui.estado == ESTADO_MENU_PRINCIPAL ||
        ui.estado == ESTADO_PAUSADO ||
        ui.estado == ESTADO_MORTO ||
        ui.estado == ESTADO_VITORIA ||
        ui.estado == ESTADO_INSTRUCOES) {
        int i;
        for (i = 0; i < numeroBotoesTela(); i++)
            if (pontoNoBotao(x, y, i)) {
                ui.botaoSelecionado = i;
                glutPostRedisplay();
                return;
            }
    }
}

void desenhaInterface(void)
{
    if (ui.estado == ESTADO_JOGANDO) {
        desenhaMira();
        desenhaBarraItens();
        desenhaCoracoes();
        desenhaInformacoes();
        desenhaObjetivo();
        return;
    }

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(ui.estado == ESTADO_MORTO ? 0.35f : 0.0f, 0.0f, 0.0f,     /* a morte avermelha */
              ui.estado == ESTADO_MENU_PRINCIPAL ? 0.58f : 0.50f);
    retangulo(0, 0, janela.largura, janela.altura);
    glDisable(GL_BLEND);

    if (ui.estado == ESTADO_INSTRUCOES) {
        desenhaInstrucoes();
        return;
    }

    if (ui.estado == ESTADO_CATALOGO) {
        desenhaCatalogo();
        return;
    }

    if (ui.estado == ESTADO_MORTO || ui.estado == ESTADO_VITORIA) {
        desenhaTelaFinal();
        return;
    }

    if (ui.estado == ESTADO_MENU_PRINCIPAL) {
        desenhaIdentidadeMenuPrincipal();
    } else {
        glColor3f(1.0f, 0.86f, 0.30f);
        desenhaTextoCentralizado(FONTE_TITULO, janela.largura / 2.0f,
                                 janela.altura * 0.72f, "PAUSADO");
    }
    desenhaBotao(0, ui.estado == ESTADO_MENU_PRINCIPAL ? "JOGAR" : "CONTINUAR");
    desenhaBotao(1, camera.modo == PRIMEIRA_PESSOA ? "VISÃO: 1ª PESSOA" : "VISÃO: 3ª PESSOA");
    if (ui.estado == ESTADO_MENU_PRINCIPAL) {
        desenhaBotao(2, "SAIR");
    } else {
        desenhaBotao(2, "INSTRUÇÕES");
        desenhaBotao(3, "SAIR");
    }

    glColor3f(0.82f, 0.82f, 0.86f);
    if (ui.estado == ESTADO_PAUSADO)
        desenhaTextoCentralizado(FONTE, janela.largura / 2.0f,
                                 janela.altura * 0.035f,
                                 "ESC ou CONTINUAR volta ao jogo");
}


/* ================================================================== */
/* MIRA E TÍTULO                                                      */
/*                                                                    */
/* Provisórios, até a interface da semana 10: uma cruz no centro da   */
/* tela e, no título da janela, FPS, vida, bloco escolhido, itens     */
/* recolhidos e dia ou noite.                                         */
/* ================================================================== */


/* Mira: uma cruz branca com borda preta, para aparecer em qualquer
   fundo. Desenhada por desenhaInterface(), já na projeção 2D em pixels,
   sem profundidade e sem luz (iniciaInterface). */
void desenhaMira(void)
{
    float cx = janela.largura / 2.0f, cy = janela.altura / 2.0f;

    glDisable(GL_TEXTURE_2D);
    glColor3f(0.0f, 0.0f, 0.0f);
    retangulo(cx - 11, cy - 3, cx + 11, cy + 3);
    retangulo(cx - 3, cy - 11, cx + 3, cy + 11);
    glColor3f(1.0f, 1.0f, 1.0f);
    retangulo(cx - 9, cy - 1, cx + 9, cy + 1);
    retangulo(cx - 1, cy - 9, cx + 1, cy + 9);

    if (jogador.recarga > 0.0f && ferramentaNaMao() == PISTOLA)
        escreveComSombra(FONTE, cx - larguraTexto(FONTE, "Recarregando") / 2.0f, cy - 40.0f,
                         "Recarregando", 1.0f, 0.85f, 0.20f);
    if (mira.progresso > 0.0f) {            /* quanto falta para o bloco quebrar */
        glColor3f(0.0f, 0.0f, 0.0f);
        retangulo(cx - 26, cy - 26, cx + 26, cy - 18);
        glColor3f(1.0f, 0.85f, 0.20f);
        retangulo(cx - 24, cy - 24, cx - 24 + 48.0f * fminf(mira.progresso, 1.0f), cy - 20);
    }
}

const char *nomeDoTipo(int tipo)
{
    switch (tipo) {
        case GRAMA:  return "Grama";
        case TERRA:  return "Terra";
        case PEDRA:  return "Pedra";
        case TRONCO: return "Tronco";
        case FOLHA:  return "Folha";
        case AREIA:  return "Areia";
        case NEVE:   return "Neve";
        case VIDRO:  return "Vidro";
        case NUVEM:  return "Nuvem";
        case ZUMBI_PELE: return "Carne";
        case EXPLOSIVO_CORPO: return "Polvora";
        case ARQUEIRO_OSSO: return "Osso";
        case BATOM_CERA: return "Cera de batom";
        case PLANTA: return "Muda";
        case MACA:   return "Maca";
        case MINERIO_DIAMANTE: return "Minerio de diamante";
        case TERRACOTA:        return "Terracota";
        case OBSIDIANA:        return "Obsidiana";
        case CHAPEU_COGUMELO:  return "Chapeu de cogumelo";
        case CAULE_COGUMELO:   return "Caule de cogumelo";
        case CERCA:            return "Cerca";
        case TOCHA:            return "Tocha";
        case GRAMA_ROSA:    return "Grama rosa";
        case FOLHA_ROSA:    return "Folha rosa";
        case AREIA_ROSA:       return "Areia rosa";
        case PETALAS:          return "Petalas";
        case FITA:             return "Fita de cetim";
        case PINCEL:           return "Pincel";
        case PLASTICO_ROSA:    return "Plastico rosa";
        case DOURADO:          return "Dourado";
        case BASTAO:           return "Cera de batom";
        case MOEDOR:           return "Moedor";
        case ESTEIRA:          return "Esteira";
        case PAPOULA:          return "Papoula";
        case MARGARIDA:        return "Margarida";
        case CAPIM:            return "Capim";
        case PICARETA:         return "Picareta";
        case PISTOLA:          return "Glock";
        default:     return "?";
    }
}

/* O título só é refeito a cada segundo (junto com o FPS) ou quando algo
   que ele mostra muda (ui.tituloSujo): ASCII puro, porque a janela do
   sistema não usa a codificação do código-fonte */
void atualizaTitulo(int fps)
{
    char titulo[256];
    int n, tipo, algum = 0;

    n = snprintf(titulo, sizeof titulo,
                 "Minecraft | %d FPS | Vida %d | Bloco: %s | %s | Itens:",
                 fps, jogador.vida, nomeDoTipo(jogador.barra[jogador.itemSelecionado]),
                 ehNoite() ? "noite" : "dia");

    for (tipo = 0; tipo < NUM_TIPOS; tipo++)
        if (jogador.contagem[tipo] > 0 && n < (int)sizeof titulo - 24) {
            n += snprintf(titulo + n, sizeof titulo - n, " %s %d",
                          nomeDoTipo(tipo), jogador.contagem[tipo]);
            algum = 1;
        }
    if (!algum)
        n += snprintf(titulo + n, sizeof titulo - n, " nenhum");
    if (alteracoes.cheio && n < (int)sizeof titulo)     /* o mundo não lembra mais edições novas */
        snprintf(titulo + n, sizeof titulo - n, " | LIMITE DE ALTERACOES: edicoes novas recusadas");

    glutSetWindowTitle(titulo);
}

