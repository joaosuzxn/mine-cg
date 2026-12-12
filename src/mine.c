#include "jogo.h"

#include "declaracoes.h"

/* ================================================================== */
/* MENU                                                               */
/*                                                                    */
/* Menu de pausa, como o do Minecraft: ESC abre e fecha, o jogo para de */
/* se mover, o cursor fica livre e a tela mostra as instruções de     */
/* movimentação por cima da cena escurecida. Com o menu aberto, Q sai do */
/* jogo.                                                              */
/* ================================================================== */


EstadoJogo estadoJogo = ESTADO_MENU_PRINCIPAL;
int botaoSelecionado = 0;
int fpsExibido = 0;

void abreMenu(void)
{
    if (estadoJogo == ESTADO_JOGANDO) {
        estadoJogo = ESTADO_PAUSADO;
        botaoSelecionado = 0;
        liberaCursor();
    }
}

void fechaMenu(void)
{
    EstadoJogo estadoAnterior = estadoJogo;
    estadoJogo = ESTADO_JOGANDO;
    capturaCursor();
#if DEMO_UI_PAUSE_CLOCK
    /* O menu principal não deve gerar um arremesso ao iniciar. O defeito
       demonstrado vale somente para o retorno de uma pausa. */
    if (estadoAnterior != ESTADO_PAUSADO)
        ultimoTempo = glutGet(GLUT_ELAPSED_TIME);
#else
    (void)estadoAnterior;
    ultimoTempo = glutGet(GLUT_ELAPSED_TIME);
#endif
}

void alternaMenu(void)
{
    if (estadoJogo == ESTADO_JOGANDO) abreMenu();
    else if (estadoJogo == ESTADO_PAUSADO) fechaMenu();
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
    glOrtho(0, larguraJanela, 0, alturaJanela, -200.0, 200.0);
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
    glBindTexture(GL_TEXTURE_2D, atlas);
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
    float disponivel = larguraJanela - 2.0f * margem;
    if (disponivel < 1.0f) disponivel = 1.0f;
    return larguraOriginal < larguraMaxima
        ? (larguraOriginal < disponivel ? larguraOriginal : disponivel)
        : (larguraMaxima < disponivel ? larguraMaxima : disponivel);
}

static void desenhaIdentidadeMenuPrincipal(void)
{
    float larguraLogo = larguraLimitada((float)texturaLogo.largura,
                                         760.0f, 40.0f);
    float alturaLogo = larguraLogo * texturaLogo.altura / texturaLogo.largura;
    float xLogo = (larguraJanela - larguraLogo) / 2.0f;
    float yLogo = alturaJanela - 28.0f - alturaLogo;

    float larguraSubtitulo = larguraLimitada((float)texturaSubtitulo.largura,
                                              380.0f, 40.0f);
    float alturaSubtitulo = larguraSubtitulo * texturaSubtitulo.altura /
                            texturaSubtitulo.largura;
    float xSubtitulo = (larguraJanela - larguraSubtitulo) / 2.0f;
    float ySubtitulo = yLogo - alturaSubtitulo + 8.0f;

    float larguraVersao = larguraLimitada((float)texturaVersao.largura,
                                           150.0f, 20.0f);
    float alturaVersao = larguraVersao * texturaVersao.altura /
                         texturaVersao.largura;

    desenhaImagemUI(&texturaLogo, xLogo, yLogo, larguraLogo, alturaLogo);
    desenhaImagemUI(&texturaSubtitulo, xSubtitulo, ySubtitulo,
                    larguraSubtitulo, alturaSubtitulo);
    desenhaImagemUI(&texturaVersao, 20.0f, 20.0f,
                    larguraVersao, alturaVersao);
}

int numeroBotoesTela(void)
{
    if (estadoJogo == ESTADO_MENU_PRINCIPAL) return 2;
    if (estadoJogo == ESTADO_PAUSADO) return 3;
    return 0; /* instrucoes: retorno pelo teclado */
}

void acionaBotaoTela(int indice)
{
    if (estadoJogo == ESTADO_MENU_PRINCIPAL) {
        if (indice == 0) fechaMenu();
        else exit(0);
    } else if (estadoJogo == ESTADO_PAUSADO) {
        if (indice == 0) fechaMenu();
        else if (indice == 1) {
            estadoJogo = ESTADO_INSTRUCOES;
            botaoSelecionado = 0;
        } else exit(0);
    } else if (estadoJogo == ESTADO_INSTRUCOES) {
        estadoJogo = ESTADO_PAUSADO;
        botaoSelecionado = 0;
    }
}

static void limitesBotao(int indice, float *x0, float *y0,
                         float *x1, float *y1)
{
    float centroY;

    if (numeroBotoesTela() == 3)
        centroY = alturaJanela * (indice == 0 ? 0.42f :
                                  indice == 1 ? 0.29f : 0.16f);
    else if (numeroBotoesTela() == 1)
        centroY = alturaJanela * 0.16f;
    else
        centroY = alturaJanela * (indice == 0 ? 0.38f : 0.25f);

    *x0 = (larguraJanela - 300.0f) / 2.0f;
    *x1 = *x0 + 300.0f;
    *y0 = centroY - 36.0f;
    *y1 = centroY + 36.0f;
}

int pontoNoBotao(int x, int y, int indice)
{
    float x0, y0, x1, y1;
    limitesBotao(indice, &x0, &y0, &x1, &y1);
#if !DEMO_UI_RAW_MOUSE_Y
    y = alturaJanela - y;
#endif
    return x >= x0 && x <= x1 && y >= y0 && y <= y1;
}

static void desenhaBotao(int indice, const char *texto)
{
    float x0, y0, x1, y1;
    limitesBotao(indice, &x0, &y0, &x1, &y1);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(indice == botaoSelecionado ? 0.10f : 0.06f,
              indice == botaoSelecionado ? 0.65f : 0.18f,
              indice == botaoSelecionado ? 0.95f : 0.25f, 0.95f);
    retangulo(x0, y0, x1, y1);
    glDisable(GL_BLEND);

    glColor3f(1.0f, 1.0f, 1.0f);
    desenhaTextoCentralizado(FONTE_TITULO, (x0 + x1) / 2.0f, y0 + 23.0f, texto);
}

/* Desenha um bloco real, reduzido e girado, dentro de um slot 2D. O
   centro e a posicao continuam em pixels; apenas a aparencia do item
   usa a geometria 3D ja existente. */
static void desenhaIconeBloco3D(int tipo, float x, float y, float lado)
{
    float tamanho = lado * 0.429f; /* aumento de 10% sobre a escala atual */

    glPushMatrix();
    glTranslatef(x + lado / 2.0f, y + lado / 2.0f, 0.0f);
    glRotatef(28.0f, 1.0f, 0.0f, 0.0f);
    glRotatef(-42.0f, 0.0f, 1.0f, 0.0f);
    glScalef(tamanho, tamanho, tamanho);
    glTranslatef(-0.5f, -0.5f, -0.5f);

    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, atlas);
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
    *x0 = (larguraJanela - *largura) / 2.0f;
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
        glColor3f(i == itemSelecionado ? 1.0f : 0.35f,
                  i == itemSelecionado ? 0.85f : 0.35f,
                  i == itemSelecionado ? 0.20f : 0.35f);
        retangulo(x - 2.0f, y0 + 10.0f, x + lado + 2.0f, y0 + lado + 14.0f);
        desenhaIconeBloco3D(tiposItens[i], x, y0 + 12.0f, lado);
        glDisable(GL_TEXTURE_2D);
        { char quantidade[16];
          sprintf(quantidade, "%d", contagem[tiposItens[i]]);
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
/* Corações da vida, como no Minecraft: dez corações logo acima da    */
/* barra, à esquerda, cada um valendo 2 pontos de VIDA_JOGADOR (20).  */
/* Com vida ímpar, o último aparece pela metade. Cada coração é um    */
/* desenho de 9 x 8 pixels, feito de quadradinhos (retangulo), com    */
/* contorno, preenchimento e um brilho:                               */
/*   K contorno   R vermelho   W brilho   . transparente              */
/* A linha 0 é a de cima. Logo depois de um dano (invulnerabilidade), */
/* o contorno pisca em branco.                                        */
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
    int pisca = invulnerabilidade > 0.0f && (int)(invulnerabilidade * 8.0f) % 2 == 0;
    int i;

    limitesBarraItens(&x0, &y0, &largura, &altura);
    glDisable(GL_TEXTURE_2D);

    for (i = 0; i < VIDA_JOGADOR / 2; i++) {
        int resto = vidaJogador - 2 * i;              /* vida que sobra para este */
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
        { "Botao esquerdo",         "quebrar bloco / atacar" },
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
        { "ESC",                    "abrir pausa ou voltar" },
        { "Q (menu)",               "sair do jogo" }
    };
    int i;
    float painelY = 78.0f;
    float painelW = larguraJanela < 868 ? larguraJanela - 48.0f : 820.0f;
    float painelX = (larguraJanela - painelW) / 2.0f;
    float painelH = alturaJanela - 120.0f;

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.03f, 0.05f, 0.08f, 0.94f);
    retangulo(painelX, painelY, painelX + painelW, painelY + painelH);
    glDisable(GL_BLEND);

    glColor3f(1.0f, 0.86f, 0.30f);
    desenhaTextoCentralizado(FONTE_TITULO, larguraJanela / 2.0f,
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
            fpsExibido, vidaJogador, ehNoite() ? "Noite" : "Dia",
            jogadorX, jogadorY, jogadorZ,
            pedacoDe((int)floorf(jogadorX)), pedacoDe((int)floorf(jogadorZ)),
            semente);
    glDisable(GL_TEXTURE_2D);
    glColor3f(1.0f, 1.0f, 1.0f);
    escreve(FONTE, 14.0f, alturaJanela - 28.0f, texto);
}

void movimentoInterface(int x, int y)
{
    if (estadoJogo == ESTADO_MENU_PRINCIPAL ||
        estadoJogo == ESTADO_PAUSADO ||
        estadoJogo == ESTADO_INSTRUCOES) {
        int i;
        for (i = 0; i < numeroBotoesTela(); i++)
            if (pontoNoBotao(x, y, i)) {
                botaoSelecionado = i;
                glutPostRedisplay();
                return;
            }
    }
}

void desenhaInterface(void)
{
    if (estadoJogo == ESTADO_JOGANDO) {
        desenhaMira();
        desenhaBarraItens();
        desenhaCoracoes();
        desenhaInformacoes();
        return;
    }

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.0f, 0.0f, 0.0f,
              estadoJogo == ESTADO_MENU_PRINCIPAL ? 0.58f : 0.50f);
    retangulo(0, 0, larguraJanela, alturaJanela);
    glDisable(GL_BLEND);

    if (estadoJogo == ESTADO_INSTRUCOES) {
        desenhaInstrucoes();
        return;
    }

    if (estadoJogo == ESTADO_MENU_PRINCIPAL) {
        desenhaIdentidadeMenuPrincipal();
    } else {
        glColor3f(1.0f, 0.86f, 0.30f);
        desenhaTextoCentralizado(FONTE_TITULO, larguraJanela / 2.0f,
                                 alturaJanela * 0.72f, "PAUSADO");
    }
    desenhaBotao(0, estadoJogo == ESTADO_MENU_PRINCIPAL ? "JOGAR" : "CONTINUAR");
    if (estadoJogo == ESTADO_MENU_PRINCIPAL) {
        desenhaBotao(1, "SAIR");
    } else {
        desenhaBotao(1, "INSTRUÇÕES");
        desenhaBotao(2, "SAIR");
    }

    glColor3f(0.82f, 0.82f, 0.86f);
    if (estadoJogo == ESTADO_PAUSADO)
        desenhaTextoCentralizado(FONTE, larguraJanela / 2.0f,
                                 alturaJanela * 0.035f,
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
    float cx = larguraJanela / 2.0f, cy = alturaJanela / 2.0f;

    glDisable(GL_TEXTURE_2D);
    glColor3f(0.0f, 0.0f, 0.0f);
    retangulo(cx - 11, cy - 3, cx + 11, cy + 3);
    retangulo(cx - 3, cy - 11, cx + 3, cy + 11);
    glColor3f(1.0f, 1.0f, 1.0f);
    retangulo(cx - 9, cy - 1, cx + 9, cy + 1);
    retangulo(cx - 1, cy - 9, cx + 1, cy + 9);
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
        case PLANTA: return "Muda";
        case MACA:   return "Maca";
        default:     return "?";
    }
}

int tituloSujo = 1;

/* O título só é refeito a cada segundo (junto com o FPS) ou quando algo
   que ele mostra muda (tituloSujo): ASCII puro, porque a janela do
   sistema não usa a codificação do código-fonte */
void atualizaTitulo(int fps)
{
    char titulo[256];
    int n, tipo, algum = 0;

    n = snprintf(titulo, sizeof titulo,
                 "Minecraft | %d FPS | Vida %d | Bloco: %s | %s | Itens:",
                 fps, vidaJogador, nomeDoTipo(tiposItens[itemSelecionado]),
                 ehNoite() ? "noite" : "dia");

    for (tipo = 0; tipo < NUM_TIPOS; tipo++)
        if (contagem[tipo] > 0 && n < (int)sizeof titulo - 24) {
            n += snprintf(titulo + n, sizeof titulo - n, " %s %d",
                          nomeDoTipo(tipo), contagem[tipo]);
            algum = 1;
        }
    if (!algum)
        snprintf(titulo + n, sizeof titulo - n, " nenhum");

    glutSetWindowTitle(titulo);
}


/* ================================================================== */
/* QUADRO E PROGRAMA PRINCIPAL                                        */
/* ================================================================== */


/* ------------------------------------------------------------------ */
/* Quadro: a GLUT chama esta função sempre que a janela precisa ser   */
/* redesenhada. A cada chamada:                                       */
/*   1. apaga a imagem anterior (cor e profundidade)                  */
/*   2. posiciona a câmera (primeira ou terceira pessoa)              */
/*   3. desenha a cena e, em terceira pessoa, o personagem            */
/*   4. mostra o resultado na tela                                    */
/*   5. atualiza a contagem de FPS                                    */
/* ------------------------------------------------------------------ */

int inicioContagem = 0;   /* início da contagem de FPS (semana 1), em ms */
int quadros = 0;          /* quadros desenhados desde inicioContagem */
int fps = 0;              /* quadros no último segundo, para o título */

void desenha(void)
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    if (modoDemonstracao) {
        /* A demonstração usa uma câmera própria, sem alterar a câmera do jogo. */
        glMatrixMode(GL_PROJECTION);
        glPushMatrix();
        glLoadIdentity();
        gluPerspective(50.0, (double)larguraJanela / (double)alturaJanela,
                       0.1, 100.0);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        gluLookAt(0.0, 2.8, 8.0, 0.0, 1.2, 0.0, 0.0, 1.0, 0.0);
        {
            const GLfloat posicaoDemo[] = { -3.0f, 6.0f, 5.0f,
                                             modoLuzPontual ? 1.0f : 0.0f };
            const GLfloat difusaDemo[] = { 0.90f, 0.90f, 0.90f, 1.0f };
            glLightfv(GL_LIGHT0, GL_POSITION, posicaoDemo);
            if (modoComponentesLuz >= 2)
                glLightfv(GL_LIGHT0, GL_DIFFUSE, difusaDemo);
        }
        glDisable(GL_FOG);                  /* a neblina é só do mundo */
        desenhaDemonstracao();
        glEnable(GL_FOG);
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glMatrixMode(GL_MODELVIEW);
    } else {
        posicionaCamera();
        atualizaCeuELuz();                  /* luz e cores, depois do gluLookAt */
        desenhaDomo();                      /* primeiro, sem profundidade */

        /* opacos antes dos semitransparentes: a mistura precisa do que
           está atrás já no buffer, e isso inclui o personagem */
        desenhaOpacos();
        desenhaItens();
        for (int i = 0; i < numInimigos; i++)
            desenhaInimigo(&inimigos[i]);
        if (modoCamera == TERCEIRA_PESSOA)
            desenhaJogador();
        s11_draw_opacas();                  /* fragmentos, antes da transparência */
        desenhaAgua();                      /* superfície da água (listas) */
        desenhaTransparentes();             /* vidro, partículas e fogueira */
        desenhaContorno();                  /* depois da cena, por cima */
    }

    /* interface 2D (semana 10): mira, barra e menus, por cima de tudo */
    iniciaInterface();
    desenhaInterface();
    terminaInterface();

    glutSwapBuffers();

    /* conta os quadros e, a cada 1000 ms, guarda o total para o título */
    quadros++;
    int agora = glutGet(GLUT_ELAPSED_TIME);
    if (agora - inicioContagem >= 1000) {
        fps = quadros;
        fpsExibido = quadros;               /* para o texto da interface */
        quadros = 0;
        inicioContagem = agora;
        tituloSujo = 1;
    }
    if (tituloSujo) {
        atualizaTitulo(fps);
        tituloSujo = 0;
    }
}

/* ------------------------------------------------------------------ */
/* Programa principal                                                 */
/* Cria a janela, registra as funções que a GLUT vai chamar em cada   */
/* situação (callbacks), liga os testes do OpenGL, constrói o mundo e */
/* entra no laço principal, de onde não sai mais.                     */
/* ------------------------------------------------------------------ */

int main(int argc, char **argv)
{
    /* janela com buffer duplo (GLUT_DOUBLE), cores RGB e buffer de
       profundidade (GLUT_DEPTH) */
    glutInit(&argc, argv);      /* tira de argv as opções da GLUT */

    /* semana 12: a semente do mundo é o primeiro argumento. Mesma
       semente, mesmo mundo; outra semente, outro mundo. */
    if (argc > 1) semente = (unsigned int)strtoul(argv[1], NULL, 10);
    printf("Semente: %u\n", semente);

    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(larguraJanela, alturaJanela);
    glutCreateWindow("Minecraft");

#ifdef _WIN32
    /* Maximiza a janela mantendo a moldura e a barra de título, e usa
       o ícone embutido no executável nos dois tamanhos da janela. */
    {
        HWND janela = GetForegroundWindow();
        HINSTANCE modulo = GetModuleHandle(NULL);
        HICON iconeGrande = (HICON)LoadImage(
            modulo, MAKEINTRESOURCE(IDI_MINECRAFT), IMAGE_ICON,
            32, 32, LR_DEFAULTSIZE);
        HICON iconePequeno = (HICON)LoadImage(
            modulo, MAKEINTRESOURCE(IDI_MINECRAFT), IMAGE_ICON,
            16, 16, LR_DEFAULTSIZE);

        if (janela != NULL) {
            if (iconeGrande != NULL)
                SendMessage(janela, WM_SETICON, ICON_BIG, (LPARAM)iconeGrande);
            if (iconePequeno != NULL)
                SendMessage(janela, WM_SETICON, ICON_SMALL, (LPARAM)iconePequeno);
            ShowWindow(janela, SW_MAXIMIZE);
        }
    }
#endif

#ifndef __APPLE__
    /* a GLEW só pode ser iniciada depois que a janela existe */
    GLenum err = glewInit();
    if (err != GLEW_OK) {
        printf("Erro GLEW: %s\n", glewGetErrorString(err));
        return 1;
    }
#endif

    printf("OpenGL %s | %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));

    carregaAtlas();                         /* lê o atlas e liga a textura */
    texSol = carregaAstro("sol.ppm");
    texLua = carregaAstro("lua.ppm");
    inicializaTexturas();                   /* texturas procedurais em memória */
    inicializaIluminacao();                 /* pipeline fixo do OpenGL 1.0 */
    inicializaShaders();                    /* água e fogo animados em GLSL */
    carregaTexturasUI();                    /* lê os elementos gráficos do menu */

    /* as teclas são lidas por estado: a repetição automática do sistema
       operacional não acrescenta nada e é desligada */
    glutIgnoreKeyRepeat(1);

    /* callbacks: a GLUT chama cada função quando o evento acontece */
    glutReshapeFunc(redimensiona);          /* janela abriu ou mudou de tamanho */
    glutDisplayFunc(desenha);               /* hora de desenhar */
    glutKeyboardFunc(teclado);              /* tecla comum pressionada */
    glutKeyboardUpFunc(tecladoSolto);       /* tecla comum solta */
    glutSpecialFunc(especial);              /* tecla especial pressionada */
    glutSpecialUpFunc(especialSolto);       /* tecla especial solta */
    glutPassiveMotionFunc(movimentoMouse);  /* mouse movido sem botão */
    glutMotionFunc(movimentoMouse);         /* mouse movido com botão */
#ifndef __APPLE__
    glutMouseWheelFunc(rodaMouse);          /* roda do mouse (freeglut) */
#endif
    glutMouseFunc(cliqueMouse);             /* clique: captura o cursor */
    glutEntryFunc(entradaJanela);           /* cursor entrou na janela */

    glutIdleFunc(atualiza);                 /* nada acontecendo: atualiza */

    glEnable(GL_DEPTH_TEST);                /* o mais próximo cobre o mais distante,
                                               não importa a ordem de desenho */
    glEnable(GL_CULL_FACE);                 /* não desenha faces de costas */
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_NORMALIZE);

    GLfloat corNeblina[4] = { 0.53f, 0.81f, 0.92f, 1.0f };  /* azul do horizonte de dia */

    glEnable(GL_FOG);
    glFogi(GL_FOG_MODE, GL_LINEAR);
    /* semana 12: a neblina esconde a borda dos pedaços ainda não
       gerados; ela fica completa a RAIO_PEDACOS pedaços do personagem,
       a menor distância até a borda do mundo gerado */
    glFogf(GL_FOG_START, 12.0f);
    glFogf(GL_FOG_END, RAIO_PEDACOS > 0 ? RAIO_PEDACOS * (float)LADO_PEDACO : 16.0f);
    glFogfv(GL_FOG_COLOR, corNeblina);

    glClearColor(0.53f, 0.81f, 0.92f, 1.0f);   /* cor de fundo: azul do céu */

    srand((unsigned)time(NULL));            /* onde os inimigos surgem */
    iniciaMundo();                          /* gera os pedaços em volta do início */
    liberaCursor();                         /* menu inicial: cursor visivel */

    ultimoTempo = glutGet(GLUT_ELAPSED_TIME);
    inicioContagem = ultimoTempo;

    s11_init();                             /* áudio e partículas (semana 11) */
    atexit(s11_shutdown);                   /* fecha o áudio ao sair com Q */
    glutMainLoop();                         /* laço principal: só sai com Q no menu */
    return 0;
}