#include "jogo.h"
#include "render/render.h"
#include "sistemas/particulas.h"
#include "mundo/mundo.h"
#include "mundo/tocha.h"
#include "entidades/jogador.h"

/* ================================================================== */
/* PARTÍCULAS (semana 11)                                             */
/*                                                                    */
/* Fragmentos de bloco, fumaça e faíscas da fogueira, respingos na    */
/* água, poeira ao aterrissar, bolhas debaixo d'água e confete da     */
/* vitória, num vetor fixo de S11_CAPACIDADE                          */
/* posições, desenhadas como billboards (a mesma geometria dos itens  */
/* da semana 8, desenhaBillboard). Quem toca o som e pede as          */
/* partículas é a fachada s11_* de audio.c.                           */
/* ================================================================== */

Particulas particulas = { .rng = 0xA11CE11u };   /* lista zerada; rng: sorteio das partículas */

float s11rand(void)
{
    particulas.rng ^= particulas.rng << 13; particulas.rng ^= particulas.rng >> 17; particulas.rng ^= particulas.rng << 5;
    return (float)(particulas.rng & 0xFFFFFFu) / 16777216.0f;
}
static float s11entre(float a, float b) { return a + (b - a) * s11rand(); }

static S11Particula *novaParticula(void)
{
    int i;
    for (i = 0; i < S11_CAPACIDADE; i++)
        if (!particulas.lista[i].vivo) { particulas.lista[i].vivo = 1; return &particulas.lista[i]; }
    return NULL;                            /* vetor cheio: a partícula se perde */
}

void emitir(int tipo, float x, float y, float z, int n, float r, float g, float b)
{
    int i;
    for (i = 0; i < n; i++) {
        S11Particula *q = novaParticula();
        if (!q) break;
        q->tipo = tipo;
        q->x = x + s11entre(-0.24f, 0.24f); q->y = y + s11entre(-0.1f, 0.2f);
        q->z = z + s11entre(-0.24f, 0.24f);
        q->r = r; q->g = g; q->b = b; q->alpha = 1.0f;
        q->total = q->vida = s11entre(.45f, 1.25f); q->tamanho = s11entre(.045f, .16f);
        q->vx = s11entre(-1.5f, 1.5f); q->vy = s11entre(1.0f, 3.0f); q->vz = s11entre(-1.5f, 1.5f);
        if (tipo == S11_FUMACA)   { q->total = q->vida = s11entre(1.3f, 2.8f); q->tamanho = s11entre(.15f, .28f);
                                    q->vx *= .12f; q->vz *= .12f; q->vy = s11entre(.25f, .65f); q->alpha = .54f; }
        if (tipo == S11_FAISCA)   { q->total = q->vida = s11entre(.2f, .62f); q->tamanho = .04f;
                                    q->vx *= .28f; q->vz *= .28f; q->vy = s11entre(.9f, 2.0f); q->g = .88f; q->b = .04f; }
        if (tipo == S11_RESPINGO) { q->total = q->vida = s11entre(.35f, .85f); q->tamanho = .045f;
                                    q->vy = s11entre(1.7f, 3.5f); q->alpha = .8f; }
        if (tipo == S11_POEIRA)   { q->total = q->vida = s11entre(.3f, .7f); q->tamanho = .075f;
                                    q->vy = s11entre(.15f, .5f); q->alpha = .8f; q->vx *= .75f; q->vz *= .75f; }
        if (tipo == S11_BOLHA)    { q->total = q->vida = s11entre(1.2f, 2.6f); q->tamanho = s11entre(.012f, .035f);
                                    q->vx *= .12f; q->vz *= .12f; q->vy = s11entre(.7f, 1.3f); q->alpha = .7f; }
        if (tipo == S11_CONFETE)  { q->total = q->vida = s11entre(2.0f, 3.5f); q->tamanho = s11entre(.035f, .07f);
                                    q->vx *= .4f; q->vz *= .4f; q->vy = s11entre(-.6f, .6f); }
    }
}

/* cor dos fragmentos e da poeira de cada material */
void corBloco(int t, float *r, float *g, float *b)
{
    switch (t) {
        case GRAMA:  *r = .38f; *g = .68f; *b = .27f; break;
        case PEDRA:  *r = .56f; *g = .57f; *b = .60f; break;
        case TRONCO: *r = .53f; *g = .35f; *b = .21f; break;
        case AREIA:  *r = .85f; *g = .75f; *b = .46f; break;
        case FOLHA:  *r = .20f; *g = .53f; *b = .18f; break;
        case GRAMA_ROSA:      *r = .94f; *g = .52f; *b = .70f; break;
        case FOLHA_ROSA:      *r = .98f; *g = .66f; *b = .80f; break;
        case PLASTICO_ROSA:   *r = .95f; *g = .40f; *b = .66f; break;
        case DOURADO:         *r = .93f; *g = .73f; *b = .28f; break;
        case BASTAO: case BATOM_CERA: *r = .86f; *g = .08f; *b = .24f; break;
        case MOEDOR: case ESTEIRA:    *r = .42f; *g = .42f; *b = .46f; break;
        case PAPOULA:         *r = .80f; *g = .14f; *b = .12f; break;
        case MARGARIDA:       *r = .92f; *g = .92f; *b = .86f; break;
        case CAPIM:           *r = .28f; *g = .52f; *b = .18f; break;
        case AREIA_ROSA:          *r = .97f; *g = .80f; *b = .86f; break;
        case NEVE:   *r = .88f; *g = .94f; *b = .98f; break;
        case VIDRO:  *r = .62f; *g = .84f; *b = .91f; break;
        case MINERIO_DIAMANTE: *r = .56f; *g = .57f; *b = .60f; break;  /* como a pedra */
        case TERRACOTA:       *r = .63f; *g = .32f; *b = .18f; break;
        case OBSIDIANA:       *r = .10f; *g = .07f; *b = .15f; break;
        case CHAPEU_COGUMELO: *r = .69f; *g = .12f; *b = .12f; break;
        case CAULE_COGUMELO:  *r = .84f; *g = .80f; *b = .71f; break;
        case EXPLOSIVO_CORPO: *r = .28f; *g = .29f; *b = .32f; break;
        case CERCA:           *r = .59f; *g = .43f; *b = .24f; break;
        case TOCHA: case TOCHA_NORTE: case TOCHA_SUL: case TOCHA_LESTE: case TOCHA_OESTE:
                              *r = .53f; *g = .35f; *b = .21f; break;  /* madeira */
        default:     *r = .53f; *g = .37f; *b = .25f;  /* terra */
    }
}

/* Fumaça e faísca na ponta das tochas por perto. Sem acumulador por tocha:
   a cada quadro cada tocha sorteia com chance dt * TAXA_FUMACA_TOCHA, o que dá
   a mesma média sem guardar estado (e sem vetor que cresça). A taxa é baixa
   para não esgotar o vetor fixo, que a fogueira e os blocos quebrados usam. */
void fumacaDasTochas(float dt)
{
    int i, k;
    float chance = dt * TAXA_FUMACA_TOCHA;
    float raio2 = RAIO_FUMACA_TOCHA * RAIO_FUMACA_TOCHA;

    for (i = 0; i < MAX_PEDACOS; i++) {
        const Pedaco *p = &mundo.pedacos[i];
        if (!p->ativo) continue;
        for (k = 0; k < p->numTochas && k < MAX_TOCHAS_PEDACO; k++) {
            int x = p->px * LADO_PEDACO + p->tochas[k][0];
            int y = p->tochas[k][1];
            int z = p->pz * LADO_PEDACO + p->tochas[k][2];
            int tipo = blocoNoMundo(x, y, z);
            float tx = x + 0.5f, ty, tz = z + 0.5f, dx, dy, dz;

            if (!ehTocha(tipo)) continue;
            if (tipo == TOCHA) ty = y + TOCHA_ALTURA;
            else {
                /* a ponta inclinada (a mesma conta de facesDaTocha): o desvio
                   em x do palito de LESTE, girado para as outras direções */
                float desvio = TOCHA_MEIO_LADO * TOCHA_COS + TOCHA_ALTURA * TOCHA_SEN - 0.5f;
                ty = y + TOCHA_BASE_PAREDE + TOCHA_ALTURA * TOCHA_COS;
                switch (tipo) {
                    case TOCHA_LESTE: tx += desvio; break;
                    case TOCHA_OESTE: tx -= desvio; break;
                    case TOCHA_SUL:   tz += desvio; break;
                    default:          tz -= desvio; break;   /* TOCHA_NORTE */
                }
            }
            dx = tx - jogador.corpo.x; dy = ty - jogador.corpo.y; dz = tz - jogador.corpo.z;
            if (dx * dx + dy * dy + dz * dz > raio2) continue;
            if (s11rand() >= chance) continue;
            emitir(S11_FUMACA, tx, ty, tz, 1, .44f, .45f, .47f);
            if (s11rand() < FAISCA_TOCHA) emitir(S11_FAISCA, tx, ty, tz, 1, 1.f, .57f, .12f);
        }
    }
}

/* A física das partículas (gravidade nos fragmentos e respingos): roda a
   cada atualização, logo depois de a fachada emitir a fumaça e as faíscas */
void atualizaParticulas(float dt, float gravidade)
{
    int i;
    for (i = 0; i < S11_CAPACIDADE; i++) if (particulas.lista[i].vivo) {
        S11Particula *q = &particulas.lista[i];
        float restante;

        q->vida -= dt;
        if (q->vida <= 0) { q->vivo = 0; continue; }
        if (q->tipo == S11_FRAGMENTO || q->tipo == S11_RESPINGO) q->vy -= gravidade * dt;
        if (q->tipo == S11_POEIRA) q->vy -= .9f * dt;
        if (q->tipo == S11_BOLHA) {         /* o empuxo já está em vy; aqui, o zigue-zague */
            q->x += .25f * sinf(9.0f * q->vida) * dt;
            q->z += .25f * cosf(7.0f * q->vida) * dt;
        }
        if (q->tipo == S11_CONFETE) {       /* leve: o ar segura a queda e o empurra de lado */
            q->vy += (-1.4f - q->vy) * fminf(1.0f, 2.0f * dt);
            q->x += .6f * sinf(5.0f * q->vida) * dt;
        }
        q->x += q->vx * dt; q->y += q->vy * dt; q->z += q->vz * dt;
        if (q->tipo == S11_FUMACA) q->tamanho += .13f * dt;
        if (q->tipo == S11_BOLHA &&         /* chegou à superfície: estoura */
            blocoNoMundo((int)floorf(q->x), (int)floorf(q->y + q->tamanho), (int)floorf(q->z)) != AGUA) {
            q->vivo = 0;
            continue;
        }
        restante = q->vida / q->total;
        if (q->tipo == S11_FRAGMENTO)    q->alpha = 1.0f;
        else if (q->tipo == S11_BOLHA)   q->alpha = .7f;
        else if (q->tipo == S11_CONFETE) q->alpha = fminf(1.0f, 4.0f * restante);
        else if (q->tipo == S11_FUMACA)  q->alpha = .54f * restante;
        else if (q->tipo == S11_FAISCA) { q->r = 1.f; q->g = .12f + .76f * restante; q->b = .04f; q->alpha = restante; }
        else                              q->alpha = .8f * restante;
    }
}

int s11_count(void)
{
    int i, n = 0;
    for (i = 0; i < S11_CAPACIDADE; i++) n += particulas.lista[i].vivo;
    return n;
}

static void desenhaParticula(S11Particula *q)
{
    float c = q->tamanho;
    /* o confete gira no ar: visto de lado, o papel fica fino */
    float largura = q->tipo == S11_CONFETE ? c * (.2f + .8f * fabsf(sinf(8.0f * q->vida))) : c;
    glColor4f(q->r, q->g, q->b, q->alpha);
    glPushMatrix();
    glTranslatef(q->x, q->y, q->z);
    desenhaBillboard(largura, -c, c, 0, 0, 0, 0);
    glPopMatrix();
}

/* Os fragmentos são opacos: desenhados antes dos semitransparentes,
   escrevendo profundidade. As outras partículas entram na fila de
   transparência da cena (desenhaTransparentes). */
void s11_draw_opacas(void)
{
    int i;
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT | GL_TEXTURE_BIT);
    glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D); glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST); glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND); glDepthMask(GL_TRUE);
    for (i = 0; i < S11_CAPACIDADE; i++)
        if (particulas.lista[i].vivo && particulas.lista[i].tipo == S11_FRAGMENTO)
            desenhaParticula(&particulas.lista[i]);
    glPopAttrib();
}

/* posição de uma partícula semitransparente, para a fila; 0 se não é */
int s11_posicao_transparente(int i, float *x, float *y, float *z)
{
    if (i < 0 || i >= S11_CAPACIDADE || !particulas.lista[i].vivo ||
        particulas.lista[i].tipo == S11_FRAGMENTO) return 0;
    *x = particulas.lista[i].x; *y = particulas.lista[i].y; *z = particulas.lista[i].z;
    return 1;
}

/* faíscas somam luz (mistura aditiva); fumaça, respingo e poeira misturam */
void s11_draw_transparente(int i)
{
    float x, y, z;
    if (!s11_posicao_transparente(i, &x, &y, &z)) return;
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT | GL_TEXTURE_BIT);
    glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D); glDisable(GL_CULL_FACE); glDisable(GL_ALPHA_TEST);
    glEnable(GL_DEPTH_TEST); glEnable(GL_BLEND); glDepthMask(GL_FALSE);
    glBlendFunc(GL_SRC_ALPHA, particulas.lista[i].tipo == S11_FAISCA ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
    desenhaParticula(&particulas.lista[i]);
    glPopAttrib();
}
