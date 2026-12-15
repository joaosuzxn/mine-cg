#include "jogo.h"
#include "render/ceu.h"
#include "mundo/geracao.h"
#include "render/texturas.h"
#include "render/render.h"
#include "render/iluminacao.h"
#include "render/camera.h"

/* ================================================================== */
/* CÉU                                                                */
/*                                                                    */
/* O relógio do dia (ceu.anguloSol) e tudo o que ele comanda: as cores do */
/* céu, da neblina e da luz, o domo, o sol e a lua, e a pergunta "é   */
/* noite?" que os inimigos fazem para saber quando surgir.            */
/* ================================================================== */


/* ------------------------------------------------------------------ */
/* Configuração do ciclo de dia e noite: define a estrutura Cor,       */
/* utilizada para representar cores RGB, e a função lerp(), que      */
/* realiza a interpolação entre duas cores. Também são definidos     */
/* o ângulo e a inclinação do percurso solar, a duração do ciclo e    */
/* as cores utilizadas para representar o céu e a iluminação durante */
/* o dia e a noite. Essas variáveis são atualizadas conforme a        */
/* passagem do tempo, permitindo a transição gradual entre os períodos.*/
/* ------------------------------------------------------------------ */

/* a struct Cor está em ceu.h */

static Cor lerp(Cor a, Cor b, float t)
{
Cor c = { a.r + (b.r - a.r) * t,
            a.g + (b.g - a.g) * t,
              a.b + (b.b - a.b) * t };
    return c;
}

#define INCLINACAO_SOL (25.0f * PI / 180.0f)    /* o caminho do sol é inclinado, para as faces +z e -z também receberem luz */

Ceu ceu = {
    .anguloSol    = 60.0f,                      /* graus: 0 nasce, 90 meio-dia, 180 se põe, 270 meia-noite */
    .duracaoCiclo = 180.0f,                     /* segundos por volta; a tecla T alterna com 20 */
    .brilho       = 1.0f,                       /* 0,25 noite a 1 dia; escurece a água */
    .pantano      = 0.0f,                       /* fora do pântano */
    .horizonte    = { 0.53f, 0.81f, 0.92f },    /* a cada quadro, essas cores são atualizadas */
    .zenite       = { 0.25f, 0.50f, 0.90f },
    .texSol = 0, .texLua = 0     /* carregadas em main */
};

static const Cor zenDia   = { 0.25f, 0.50f, 0.90f }, zenNoite = { 0.01f, 0.01f, 0.06f };
static const Cor horDia   = { 0.53f, 0.81f, 0.92f }, horNoite = { 0.04f, 0.05f, 0.12f };
static const Cor luzDia   = { 1.00f, 0.96f, 0.88f }, luzNoite = { 0.10f, 0.12f, 0.25f };
/* o céu do pântano: verde-acinzentado turvo, que escurece com o mesmo t da noite */
static const Cor panDia   = { 0.36f, 0.42f, 0.32f }, panNoite = { 0.02f, 0.03f, 0.03f };

static float lerpf(float a, float b, float t) { return a + (b - a) * t; }

/* Anda de atual até o alvo na proporção 1 - e^(-dt/T): igual em qualquer taxa de
   quadros e nunca passa do alvo, por maior que seja o dt. */
float aproximaPantano(float atual, float alvo, float dt)
{
    return atual + (alvo - atual) * (1.0f - expf(-dt / TEMPO_NEBLINA_PANTANO));
}

static const Cor ambDia   = { 0.35f, 0.35f, 0.40f }, ambNoite = { 0.07f, 0.07f, 0.14f };

/* ------------------------------------------------------------------ */
/* Carregamento dos astros: a função carregaAstro() lê as imagens do   */
/* sol e da lua no formato PPM e converte seus dados para RGBA.        */
/* Uma cor específica (magenta) é utilizada como transparência,       */
/* permitindo que apenas o desenho dos astros seja exibido, sem       */
/* o fundo da imagem. As texturas são enviadas para a GPU e utilizam   */
/* filtragem NEAREST para preservar a aparência pixelada do jogo.     */
/* ------------------------------------------------------------------ */

GLuint carregaAstro(const char *nome)
{
    int l, a, i;
    unsigned char *rgb = lerPPM(nome, &l, &a);
    unsigned char *rgba;
    GLuint tex;

    if (rgb == NULL) { printf("Erro: não consegui ler %s\n", nome); exit(1); }

    rgba = (unsigned char *)malloc(4 * l * a);
    for (i = 0; i < l * a; i++) {
        rgba[4*i]   = rgb[3*i];
        rgba[4*i+1] = rgb[3*i+1];
        rgba[4*i+2] = rgb[3*i+2];
        rgba[4*i+3] = (rgb[3*i] == 255 && rgb[3*i+1] == 0 && rgb[3*i+2] == 255) ? 0 : 255;
    }

    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, l, a, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);   /* pixelado, como o resto */
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, render.atlas);

    free(rgb);
    free(rgba);
    return tex;
}

/* ------------------------------------------------------------------ */
/* Cálculo da posição solar e atualização da iluminação: a função    */
/* direcaoDoSol() determina a direção da luz conforme o ângulo do sol, */
/* considerando a inclinação do seu percurso. A função suave()       */
/* suaviza as transições entre os valores, evitando mudanças bruscas. */
/* Já atualizaCeuELuz() utiliza a altura do sol para interpolar as     */
/* cores do céu, da luz ambiente e da iluminação direta. Também       */
/* atualiza a posição da fonte de luz, a cor da neblina e a cor usada  */
/* para limpar a tela, fazendo o ambiente acompanhar o ciclo.         */
/* ------------------------------------------------------------------ */

static void direcaoDoSol(float a, float *x, float *y, float *z)
{
    *x = cosf(a);
    *y = sinf(a) * cosf(INCLINACAO_SOL);
    *z = sinf(a) * sinf(INCLINACAO_SOL);
}

void atualizaCeuELuz(void)
{
    float a = ceu.anguloSol * PI / 180.0f;
    float altura = sinf(a);                             /* +1 meio-dia, -1 meia-noite */
    float t = suave((altura + 0.15f) / 0.35f);          /* 0 noite, 1 dia */
    float forca = suave(fabsf(altura) / 0.25f);         /* a luz direta some perto do horizonte */
    float sx, sy, sz, sinal = (altura >= 0.0f) ? 1.0f : -1.0f;
    Cor luz, amb;
    float pantanoLuz;
    GLfloat pos[4], dif[4], esp[4], am4[4], neb[4];

    direcaoDoSol(a, &sx, &sy, &sz);

    ceu.zenite    = lerp(zenNoite, zenDia, t);
    ceu.horizonte = lerp(horNoite, horDia, t);
    luz = lerp(luzNoite, luzDia, t);
    amb = lerp(ambNoite, ambDia, t);

    /* no pântano o céu e a neblina puxam para o verde turvo, e a luz cai;
       com pantano = 0 nada disso muda um valor */
    {
        float p = ceu.pantano, fator = lerpf(1.0f, LUZ_PANTANO, p);
        Cor turvo = lerp(panNoite, panDia, t);

        ceu.zenite    = lerp(ceu.zenite, turvo, p);
        ceu.horizonte = lerp(ceu.horizonte, turvo, p);
        luz.r *= fator; luz.g *= fator; luz.b *= fator;
        amb.r *= fator; amb.g *= fator; amb.b *= fator;
        glFogf(GL_FOG_START, lerpf(12.0f, NEBLINA_PANTANO_INICIO, p));
        glFogf(GL_FOG_END, lerpf(RAIO_PEDACOS > 0 ? RAIO_PEDACOS * (float)LADO_PEDACO : 16.0f,
                                 NEBLINA_PANTANO_FIM, p));
        pantanoLuz = fator;
    }

    /* de dia a luz vem do sol; de noite, da lua (lado oposto) */
    pos[0] = sinal * sx; pos[1] = sinal * sy; pos[2] = sinal * sz; pos[3] = 0.0f;
    dif[0] = luz.r * forca; dif[1] = luz.g * forca; dif[2] = luz.b * forca; dif[3] = 1.0f;
    am4[0] = amb.r; am4[1] = amb.g; am4[2] = amb.b; am4[3] = 1.0f;
    neb[0] = ceu.horizonte.r; neb[1] = ceu.horizonte.g; neb[2] = ceu.horizonte.b; neb[3] = 1.0f;

    if (demo.luzPontual) {                              /* tecla O: a lâmpada */
        defineLuzDoCenario();
        dif[0] = dif[1] = dif[2] = 0.9f;
    } else {
        glLightfv(GL_LIGHT0, GL_POSITION, pos);         /* depois do gluLookAt! */
    }
    /* teclas 1, 2 e 3 na demonstração: só ambiente, + difusa, + especular */
    esp[0] = dif[0] * 0.85f; esp[1] = dif[1] * 0.85f; esp[2] = dif[2] * 0.85f; esp[3] = 1.0f;
    if (demo.componentesLuz < 3) esp[0] = esp[1] = esp[2] = 0.0f;
    if (demo.componentesLuz < 2) dif[0] = dif[1] = dif[2] = 0.0f;
    glLightfv(GL_LIGHT0, GL_DIFFUSE, dif);
    glLightfv(GL_LIGHT0, GL_SPECULAR, esp);
    ceu.brilho = (0.25f + 0.75f * t) * pantanoLuz;     /* para o shader da água */
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, am4);
    glFogfv(GL_FOG_COLOR, neb);                         /* neblina = cor do horizonte */
    glClearColor(neb[0], neb[1], neb[2], 1.0f);
}

/* ------------------------------------------------------------------ */
/* Representação dos astros: a função astro() desenha o sol ou a lua  */
/* utilizando uma textura aplicada sobre um quadrilátero. O tamanho e */
/* a distância do objeto são definidos pelos parâmetros da função.   */
/* O quadrilátero é desenhado em um plano perpendicular ao eixo X,    */
/* permitindo representar os astros no domo celeste.                 */
/* ------------------------------------------------------------------ */

static void astro(GLuint tex, float tam, float dist)
{
    glBindTexture(GL_TEXTURE_2D, tex);
    glBegin(GL_QUADS);                  /* quadrado no plano x = dist, de frente para a origem */
    glTexCoord2f(0, 1); glVertex3f(dist, -tam, -tam);
    glTexCoord2f(1, 1); glVertex3f(dist, -tam,  tam);
    glTexCoord2f(1, 0); glVertex3f(dist,  tam,  tam);
    glTexCoord2f(0, 0); glVertex3f(dist,  tam, -tam);
    glEnd();
}

/* ------------------------------------------------------------------ */
/* Renderização do domo celeste: a função desenhaDomo() constrói uma  */
/* esfera celeste simplificada utilizando faixas e fatias de          */
/* quadriláteros, com interpolação de cores entre o horizonte e o      */
/* zênite. O domo acompanha a posição da câmera, dando a impressão de  */
/* que o céu envolve o jogador.                                        */
/*                                                                    */
/* Também são desenhados o sol e a lua, posicionados conforme o       */
/* ângulo do ciclo. A lua aparece no lado oposto ao sol, e ambos       */
/* desaparecem parcialmente abaixo do horizonte. Para a renderização, */
/* são ajustados temporariamente os estados de profundidade,          */
/* iluminação, neblina, texturas e transparência.                     */
/* ------------------------------------------------------------------ */

void desenhaDomo(void)
{
    const int FAIXAS = 12, FATIAS = 24;
    const float ELEV_MIN = -PI / 8.0f;      /* um pouco abaixo do horizonte */
    float ox, oy, oz;
    int i, j, k;

    if (camera.ortografica) return;          /* o domo não faz sentido na ortográfica */

    posicaoDoOlho(&ox, &oy, &oz);

    glPushMatrix();
    glTranslatef(ox, oy, oz);               /* regra 1: preso à câmera */

    glDepthMask(GL_FALSE);                  /* regra 2: sem profundidade */
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);

    for (i = 0; i < FAIXAS; i++) {          /* uma faixa por anel de altura */
        float e0 = ELEV_MIN + (PI / 2 - ELEV_MIN) * i / FAIXAS;
        float e1 = ELEV_MIN + (PI / 2 - ELEV_MIN) * (i + 1) / FAIXAS;
        float e[2];
        e[0] = e0; e[1] = e1;

        glBegin(GL_QUAD_STRIP);
        for (j = 0; j <= FATIAS; j++) {
            float az = 2.0f * PI * j / FATIAS;
            for (k = 0; k < 2; k++) {
                float u = sinf(e[k]);       /* 0 no horizonte, 1 no zênite */
                Cor c;
                if (u < 0.0f) u = 0.0f;
                u = powf(u, 0.6f);          /* faixa do horizonte mais larga */
                c = lerp(ceu.horizonte, ceu.zenite, u);
                glColor3f(c.r, c.g, c.b);
                glVertex3f(cosf(e[k]) * cosf(az),
                           sinf(e[k]),
                           cosf(e[k]) * sinf(az));
            }
        }
        glEnd();
    }

    /* --- sol e lua: presos ao céu, não são billboards --- */
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor3f(1.0f, 1.0f, 1.0f);

    if (sinf(ceu.anguloSol * PI / 180.0f) > -0.2f) {        /* some abaixo do horizonte */
        glPushMatrix();
        glRotatef(25.0f, 1, 0, 0);                      /* a mesma inclinação da luz */
        glRotatef(ceu.anguloSol, 0, 0, 1);                  /* o ângulo que gira a luz */
        astro(ceu.texSol, 0.08f, 0.9f);
        glPopMatrix();
    }
    if (sinf(ceu.anguloSol * PI / 180.0f) < 0.2f) {
        glPushMatrix();
        glRotatef(25.0f, 1, 0, 0);
        glRotatef(ceu.anguloSol + 180.0f, 0, 0, 1);         /* lua: lado oposto ao sol */
        astro(ceu.texLua, 0.06f, 0.9f);
        glPopMatrix();
    }

    glDisable(GL_BLEND);
    glBindTexture(GL_TEXTURE_2D, render.atlas);

    glDepthMask(GL_TRUE);                   /* devolve o estado */
    glEnable(GL_CULL_FACE);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_FOG);
    glEnable(GL_LIGHTING);
    glPopMatrix();
}


/* ================================================================== */
/* DIA E NOITE                                                        */
/*                                                                    */
/* O relógio é o ângulo do sol da semana 8 (ceu.anguloSol, atualizado em */
/* atualiza()). A altura do sol é sen(ângulo): positiva de dia,       */
/* negativa à noite. Os inimigos usam isto para saber quando surgir.  */
/* ================================================================== */


int ehNoite(void)
{
    return sinf(ceu.anguloSol * PI / 180.0f) < -0.15f;
}
