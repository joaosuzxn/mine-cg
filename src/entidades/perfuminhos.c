#include "jogo.h"
#include "entidades/perfuminhos.h"
#include "entidades/jogador.h"
#include "mundo/mundo.h"
#include "render/render.h"
#include "sistemas/audio.h"
#include "sistemas/objetivo.h"
#include "sistemas/particulas.h"

/* ================================================================== */
/* PERFUMINHOS                                                        */
/*                                                                    */
/* Na esteira, cada linha leva um perfuminho por vez, e ele é só um   */
/* número: quantos blocos já andou. Não há física nem colisão; a      */
/* posição sai da conta. No fim da linha ele afunda no moedor, vira   */
/* glitter, e outro sai da máquina depois de uma espera. Quebrar o    */
/* moedor solta o da linha: aí sim ele ganha um Corpo, como os itens, */
/* e vai aos pulinhos atrás do jogador.                               */
/* ================================================================== */

Perfuminhos perfuminhos = { .temFabrica = 0 };

#define INICIO_DA_QUEDA (X_MOEDOR - X_ESTEIRA + 0.2f)   /* a partir daqui afunda entre os rolos */
#define FIM_DA_LINHA    (X_MOEDOR - X_ESTEIRA + 1.0f)

int avancaLinha(LinhaDaFabrica *l, float dt)
{
    if (l->espera > 0.0f) {
        l->espera -= dt;
        if (l->espera <= 0.0f) { l->espera = 0.0f;  l->pos = 0.0f; }
        return 0;
    }
    l->pos += VELOCIDADE_ESTEIRA * dt;
    if (l->pos < FIM_DA_LINHA) return 0;
    l->pos = 0.0f;
    l->espera = ESPERA_ESTEIRA;
    return 1;
}

/* os pés do perfuminho da linha, no mundo */
static void posicaoNaLinha(int linha, float *x, float *y, float *z)
{
    const LinhaDaFabrica *l = &perfuminhos.linhas[linha];
    int mx, my, mz;

    moedorDaLinha(&perfuminhos.fabrica, linha, &mx, &my, &mz);
    *x = perfuminhos.fabrica.x + X_ESTEIRA + l->pos;
    *y = my + 1.0f;
    *z = mz + 0.5f;
    if (l->pos > INICIO_DA_QUEDA) *y -= (l->pos - INICIO_DA_QUEDA) * 1.0f;
}

/* a linha funciona: moedor inteiro e num pedaço gerado */
static int linhaFunciona(int linha)
{
    int x, y, z;

    moedorDaLinha(&perfuminhos.fabrica, linha, &x, &y, &z);
    return blocoNoMundo(x, y, z) == MOEDOR;
}

static void glitter(float x, float y, float z, int n)
{
    emitir(S11_CONFETE, x, y, z, n, 1.00f, 0.45f, 0.75f);
    emitir(S11_CONFETE, x, y, z, n / 2, 1.00f, 0.85f, 0.40f);
    emitir(S11_FAISCA,  x, y, z, n / 2, 1.00f, 0.80f, 0.90f);
}

static void andaLivre(PerfuminhoLivre *p, float dt)
{
    Corpo *c = &p->corpo;
    float dx = jogador.corpo.x - c->x, dz = jogador.corpo.z - c->z;
    float d = sqrtf(dx * dx + dz * dz), vx = 0.0f, vz = 0.0f;
    int b;

    if (d > 0.01f) p->yaw = atan2f(dx, -dz) * 180.0f / PI;
    if (d > DISTANCIA_SEGUE) {
        vx = dx / d * VELOCIDADE_PERFUMINHO;
        vz = dz / d * VELOCIDADE_PERFUMINHO;
    }
    p->pulo -= dt;
    if (c->noChao && p->pulo <= 0.0f) {     /* pulinho: de festa quando parado, para subir degrau quando anda */
        c->vy = VELOCIDADE_PULO;
        p->pulo = 0.4f + 0.5f * s11rand();
    }
    c->vy -= GRAVIDADE * dt;
    if (corpoNaAgua(c)) c->vy = 2.5f;       /* vidro cheio de ar: boia */
    if (c->vy < -VELOCIDADE_QUEDA_MAXIMA) c->vy = -VELOCIDADE_QUEDA_MAXIMA;
    b = moveCorpo(c, vx * dt, c->vy * dt, vz * dt);
    if (b & (BLOQ_BAIXO | BLOQ_CIMA)) c->vy = 0.0f;
    if (vx != 0.0f || vz != 0.0f) p->fase += FASE_POR_BLOCO * VELOCIDADE_PERFUMINHO * dt;
}

void atualizaPerfuminhos(float dt)
{
    Fabrica f;
    int i, tem = fabricaPerto(jogador.corpo.x, jogador.corpo.z, &f);

    if (tem && (!perfuminhos.temFabrica || f.x != perfuminhos.fabrica.x || f.z != perfuminhos.fabrica.z)) {
        perfuminhos.fabrica = f;            /* outra fábrica: as linhas começam desencontradas */
        for (i = 0; i < NUM_LINHAS; i++) {
            perfuminhos.linhas[i].pos = 3.0f * i;
            perfuminhos.linhas[i].espera = 0.0f;
        }
    }
    perfuminhos.temFabrica = tem;

    if (tem) {
        perfuminhos.giro = fmodf(perfuminhos.giro + 200.0f * dt, 360.0f);
        for (i = 0; i < NUM_LINHAS; i++) {
            float x, y, z, dx, dz;

            if (!linhaFunciona(i)) continue;
            posicaoNaLinha(i, &x, &y, &z);
            if (!avancaLinha(&perfuminhos.linhas[i], dt)) continue;
            dx = x - jogador.corpo.x;  dz = z - jogador.corpo.z;
            if (dx * dx + dz * dz > DISTANCIA_VE_PERDA * DISTANCIA_VE_PERDA) continue;
            glitter(x, y + 0.6f, z, 16);
            s11_moedor(x, y, z);
            contaPerda();
        }
    }

    for (i = 0; i < perfuminhos.numLivres; i++) {
        PerfuminhoLivre *p = &perfuminhos.livres[i];
        float dx = p->corpo.x - jogador.corpo.x, dz = p->corpo.z - jogador.corpo.z;

        /* ficou para trás ou o pedaço dele foi descartado: já está a salvo, some */
        if (dx * dx + dz * dz > DISTANCIA_SOME_PERFUMINHO * DISTANCIA_SOME_PERFUMINHO ||
            pedacoEm(pedacoDe((int)floorf(p->corpo.x)), pedacoDe((int)floorf(p->corpo.z))) == NULL) {
            perfuminhos.livres[i--] = perfuminhos.livres[--perfuminhos.numLivres];
            continue;
        }
        andaLivre(p, dt);
    }
}

/* O resgate. Se a linha estava na espera, solta o que ia sair da máquina. */
void moedorQuebrado(int x, int y, int z)
{
    int linha;

    if (!perfuminhos.temFabrica) return;
    for (linha = 0; linha < NUM_LINHAS; linha++) {
        int mx, my, mz;
        float px, py, pz;

        moedorDaLinha(&perfuminhos.fabrica, linha, &mx, &my, &mz);
        if (mx != x || my != y || mz != z) continue;

        if (perfuminhos.linhas[linha].pos > INICIO_DA_QUEDA)
            perfuminhos.linhas[linha].pos = INICIO_DA_QUEDA;    /* escapou no último instante */
        posicaoNaLinha(linha, &px, &py, &pz);
        if (perfuminhos.numLivres < MAX_LIVRES) {
            PerfuminhoLivre *p = &perfuminhos.livres[perfuminhos.numLivres++];

            memset(p, 0, sizeof *p);
            p->corpo.x = px;  p->corpo.y = py + 0.01f;  p->corpo.z = pz;
            p->corpo.vy = VELOCIDADE_PULO;
            p->corpo.largura = LARGURA_PERFUMINHO;
            p->corpo.altura = ALTURA_PERFUMINHO;
        }
        glitter(px, py + 0.5f, pz, 10);
        emitir(S11_FAISCA, x + 0.5f, y + 0.8f, z + 0.5f, 20, 1.0f, 0.75f, 0.30f);
        s11_perfuminho(px, py, pz);
        contaResgate();
        return;
    }
}

void esvaziaPerfuminhos(void)
{
    memset(&perfuminhos, 0, sizeof perfuminhos);
}

/* ------------------------------------------------------------------ */
/* Desenho: um frasco de 0,45 x 0,7 com a frente em -z. assustado     */
/* arregala os olhos e treme os braços; salvo, sorri.                 */
/* ------------------------------------------------------------------ */

static void desenhaPerfuminho(float x, float y, float z, float yaw, float fase, int assustado)
{
    float passo = 0.06f * sinf(fase), olho = assustado ? 0.11f : 0.08f;
    float braco = assustado ? 140.0f + 25.0f * sinf(fase * 3.0f) : 30.0f + 20.0f * sinf(fase);
    int lado;

    glPushMatrix();
    glTranslatef(x, y, z);
    glRotatef(-yaw, 0.0f, 1.0f, 0.0f);

    caixa(FRASCO_ESCURO, -0.14f, 0.00f, -0.05f + passo, 0.10f, 0.14f, 0.12f);   /* as perninhas */
    caixa(FRASCO_ESCURO,  0.04f, 0.00f, -0.05f - passo, 0.10f, 0.14f, 0.12f);
    caixa(FRASCO_ROSA,   -0.20f, 0.12f, -0.14f, 0.40f, 0.36f, 0.28f);   /* o vidro */
    caixa(OLHO_BRANCO,   -0.15f, 0.15f, -0.146f, 0.30f, 0.09f, 0.01f);  /* o rótulo */
    caixa(COR_DOURADA,   -0.07f, 0.48f, -0.07f, 0.14f, 0.05f, 0.14f);   /* o gargalo */
    caixa(FRASCO_ESCURO, -0.11f, 0.53f, -0.10f, 0.22f, 0.15f, 0.20f);   /* a tampa */
    for (lado = -1; lado <= 1; lado += 2) {
        float cx = 0.09f * lado;

        caixa(OLHO_BRANCO, cx - olho / 2.0f, 0.33f, -0.150f, olho, olho, 0.012f);
        caixa(FRASCO_PUPILA, cx - 0.02f, 0.34f, -0.156f, 0.04f, 0.05f, 0.010f);
        glPushMatrix();                     /* os bracinhos, presos no ombro */
        glTranslatef(0.20f * lado, 0.36f, 0.0f);
        glRotatef(braco * lado, 0.0f, 0.0f, 1.0f);
        caixa(FRASCO_ESCURO, -0.025f, -0.18f, -0.025f, 0.05f, 0.18f, 0.05f);
        glPopMatrix();
    }
    if (assustado) caixa(FRASCO_PUPILA, -0.03f, 0.26f, -0.150f, 0.06f, 0.05f, 0.012f);  /* a boca aberta */
    else           caixa(FRASCO_PUPILA, -0.06f, 0.28f, -0.150f, 0.12f, 0.02f, 0.012f);  /* o sorriso */
    glPopMatrix();
}

/* Os dois rolos dentados na boca do moedor, girando um contra o outro */
static void desenhaRolos(int x, int y, int z)
{
    int rolo, dente;

    for (rolo = -1; rolo <= 1; rolo += 2) {
        glPushMatrix();
        glTranslatef(x + 0.5f + 0.22f * rolo, y + 1.0f, z + 0.5f);
        glRotatef(-perfuminhos.giro * rolo, 0.0f, 0.0f, 1.0f);      /* os dentes puxam para baixo no meio */
        for (dente = 0; dente < 3; dente++) {
            caixa(COR_METAL, -0.19f, -0.05f, -0.42f, 0.38f, 0.10f, 0.84f);
            glRotatef(60.0f, 0.0f, 0.0f, 1.0f);
        }
        glPopMatrix();
    }
}

void desenhaPerfuminhos(void)
{
    int i, k;

    for (i = 0; perfuminhos.temFabrica && i < NUM_LINHAS; i++) {
        int mx, my, mz;
        float x, y, z;

        if (!linhaFunciona(i)) continue;
        moedorDaLinha(&perfuminhos.fabrica, i, &mx, &my, &mz);
        desenhaRolos(mx, my, mz);
        for (k = X_ESTEIRA; k < X_MOEDOR; k++)      /* as ripas da esteira, que andam com ela */
            caixa(FRASCO_ESCURO, perfuminhos.fabrica.x + k + fmodf(perfuminhos.linhas[i].pos, 1.0f) * 0.9f,
                  my + 1.0f, mz + 0.08f, 0.10f, 0.02f, 0.84f);
        if (perfuminhos.linhas[i].espera > 0.0f) continue;
        posicaoNaLinha(i, &x, &y, &z);
        desenhaPerfuminho(x, y, z, 90.0f, perfuminhos.linhas[i].pos * 9.0f, 1);
    }
    for (i = 0; i < perfuminhos.numLivres; i++) {
        const PerfuminhoLivre *p = &perfuminhos.livres[i];

        desenhaPerfuminho(p->corpo.x, p->corpo.y, p->corpo.z, p->yaw, p->fase, 0);
    }
}
