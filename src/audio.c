#include "jogo.h"
#include "render.h"
#include "audio.h"


/* Semana 11: áudio pela miniaudio, biblioteca de um arquivo só (domínio
   público ou MIT-0, https://github.com/mackron/miniaudio). Com
   -DS11_SEM_AUDIO o jogo compila sem ela: as funções abaixo só fingem
   que não há dispositivo de som, e as partículas continuam. */
#ifdef S11_SEM_AUDIO
#define MA_SUCCESS 0
#define MA_TRUE 1
#define MA_FALSE 0
typedef int ma_result;
typedef struct { int sem_audio; } ma_engine;
typedef struct { int sem_audio; } ma_sound;
static ma_result ma_engine_init(void *o, ma_engine *m) { (void)o; (void)m; return -1; }
static void ma_engine_uninit(ma_engine *m) { (void)m; }
static ma_result ma_engine_play_sound(ma_engine *m, const char *f, void *x) { (void)m; (void)f; (void)x; return -1; }
static ma_result ma_sound_init_from_file(ma_engine *m, const char *f, unsigned a, void *b, void *c, ma_sound *s) { (void)m; (void)f; (void)a; (void)b; (void)c; (void)s; return -1; }
static void ma_sound_set_looping(ma_sound *m, int b) { (void)m; (void)b; }
static void ma_sound_set_volume(ma_sound *m, float b) { (void)m; (void)b; }
static void ma_sound_set_spatialization_enabled(ma_sound *m, int b) { (void)m; (void)b; }
static void ma_sound_set_min_distance(ma_sound *m, float v) { (void)m; (void)v; }
static void ma_sound_set_max_distance(ma_sound *m, float v) { (void)m; (void)v; }
static void ma_sound_set_rolloff(ma_sound *m, float v) { (void)m; (void)v; }
static void ma_sound_set_position(ma_sound *m, float x, float y, float z) { (void)m; (void)x; (void)y; (void)z; }
static void ma_engine_listener_set_position(ma_engine *m, int i, float x, float y, float z) { (void)m; (void)i; (void)x; (void)y; (void)z; }
static void ma_engine_listener_set_direction(ma_engine *m, int i, float x, float y, float z) { (void)m; (void)i; (void)x; (void)y; (void)z; }
static ma_result ma_sound_start(ma_sound *m) { (void)m; return -1; }
static void ma_sound_uninit(ma_sound *m) { (void)m; }
#else
#include "miniaudio.h"
#endif


/* ================================================================== */
/* ÁUDIO E PARTÍCULAS (semana 11)                                     */
/*                                                                    */
/* Sons dos eventos do jogo (quebrar, colocar, pular, recolher,       */
/* atingir, levar dano), passos conforme o material sob os pés, sons  */
/* contínuos de fogo e água que vêm da posição deles (áudio           */
/* posicional) e ambiente de dia e de noite. O áudio usa a miniaudio  */
/* (miniaudio.h, biblioteca de um arquivo só, domínio público ou      */
/* MIT-0, https://github.com/mackron/miniaudio). Os WAV ficam em      */
/* sons/; origem e créditos em ORIGEM_E_LICENCAS.md e                 */
/* FONTES_DOS_SONS.md.                                                */
/*                                                                    */
/* Partículas: fragmentos de bloco, fumaça e faíscas da fogueira,     */
/* respingos na água e poeira ao aterrissar, num vetor fixo de        */
/* S11_CAPACIDADE posições, desenhadas como billboards (a mesma       */
/* geometria dos itens da semana 8, desenhaBillboard).                */
/*                                                                    */
/* Os sons são tocados nos eventos e em atualiza(), nunca no desenho. */
/* ================================================================== */


#define S11_FRAGMENTO 0
#define S11_FUMACA    1
#define S11_FAISCA    2
#define S11_RESPINGO  3
#define S11_POEIRA    4

typedef struct {
    float x, y, z, vx, vy, vz, vida, total, tamanho, r, g, b, alpha;
    int tipo, vivo;
} S11Particula;

static S11Particula particulas[S11_CAPACIDADE];
static ma_engine motorAudio;
static ma_sound somFogo, somAgua, somDia, somNoite;
static int audioOK = 0, loopsOK = 0;
static float passoAntigoX = 0, passoAntigoZ = 0, passosAcumulados = 0;
static int primeiroPasso = 1, estavaNaAgua = 0;
static float acumuladorFogo = 0;
static uint32_t s11_rng = 0xA11CE11u;       /* sorteio das partículas */
static uint32_t audio_rng = 0x71A0D11u;     /* sorteio das variantes de som */
static int ultimaVariante = -1;

static float s11rand(void)
{
    s11_rng ^= s11_rng << 13; s11_rng ^= s11_rng >> 17; s11_rng ^= s11_rng << 5;
    return (float)(s11_rng & 0xFFFFFFu) / 16777216.0f;
}
static float s11entre(float a, float b) { return a + (b - a) * s11rand(); }

static void tocar(const char *arq)
{
    if (audioOK) {
        ma_result r = ma_engine_play_sound(&motorAudio, arq, NULL);
        if (r != MA_SUCCESS) fprintf(stderr, "[Semana11] WAV indisponivel: %s\n", arq);
    }
}

/* Três variantes de cada som curto (sons/x.wav, x_2.wav, x_3.wav),
   sem repetir a anterior; sorteio próprio, que não mexe nas partículas */
static void tocarVar(const char *prefixo)
{
    char caminho[96];
    int v;

    audio_rng = 1664525u * audio_rng + 1013904223u;
    v = (int)((audio_rng >> 16) % 3u);
    if (v == ultimaVariante) v = (v + 1) % 3;
    ultimaVariante = v;
    if (v == 0) snprintf(caminho, sizeof caminho, "sons/%s.wav", prefixo);
    else        snprintf(caminho, sizeof caminho, "sons/%s_%d.wav", prefixo, v + 1);
    tocar(caminho);
}

static const char *materialSom(int tipo)
{
    switch (tipo) {
        case PEDRA:  return "pedra";
        case TRONCO: return "madeira";
        case AREIA:  return "areia";
        case NEVE:   return "neve";
        case VIDRO:  return "vidro";
        default:     return "grama";    /* terra, folhas e plantas: solo e vegetação */
    }
}

/* acao: "passo", "quebrar" ou "colocar". Os sons de grama de quebrar e
   colocar não têm o material no nome (sons/quebrar.wav) */
static void tocarMaterial(const char *acao, int tipo)
{
    char prefixo[48];
    const char *m = materialSom(tipo);

    if (strcmp(acao, "passo") != 0 && strcmp(m, "grama") == 0)
        snprintf(prefixo, sizeof prefixo, "%s", acao);
    else
        snprintf(prefixo, sizeof prefixo, "%s_%s", acao, m);
    tocarVar(prefixo);
}

/* fora do jogo (menu, pausa, demonstração): silencia os sons contínuos */
void s11_audio_pause(void)
{
    if (!audioOK) return;
    if (loopsOK & 1) ma_sound_set_volume(&somFogo, 0);
    if (loopsOK & 2) ma_sound_set_volume(&somAgua, 0);
    if (loopsOK & 4) ma_sound_set_volume(&somDia, 0);
    if (loopsOK & 8) ma_sound_set_volume(&somNoite, 0);
    primeiroPasso = 1;
    passosAcumulados = 0;
}

static int iniciaLoop(ma_sound *som, const char *arq, int posicional)
{
    if (ma_sound_init_from_file(&motorAudio, arq, 0, NULL, NULL, som) != MA_SUCCESS) return 0;
    ma_sound_set_looping(som, MA_TRUE);
    ma_sound_set_volume(som, 0.0f);
    ma_sound_set_spatialization_enabled(som, posicional ? MA_TRUE : MA_FALSE);
    if (posicional) {                       /* volume cai com a distância */
        ma_sound_set_min_distance(som, 2.5f);
        ma_sound_set_max_distance(som, 25.0f);
        ma_sound_set_rolloff(som, 0.85f);
    }
    ma_sound_start(som);
    return 1;
}

int s11_init(void)
{
#ifdef S11_SEM_AUDIO
    fprintf(stderr, "[Semana11] Modo de teste SEM AUDIO: particulas visuais ativas.\n");
#endif
    s11_rng = 0xA11CE11u; audio_rng = 0x71A0D11u; ultimaVariante = -1;
    audioOK = 0; loopsOK = 0;
    primeiroPasso = 1; passosAcumulados = 0; estavaNaAgua = 0; acumuladorFogo = 0;
    memset(particulas, 0, sizeof particulas);
    if (ma_engine_init(NULL, &motorAudio) != MA_SUCCESS) {
        fprintf(stderr, "[Semana11] Sem dispositivo de audio; particulas continuam ativas.\n");
        return 0;
    }
    audioOK = 1;
    if (iniciaLoop(&somFogo,  "sons/fogo.wav",  1)) loopsOK |= 1;
    if (iniciaLoop(&somAgua,  "sons/agua.wav",  1)) loopsOK |= 2;
    if (iniciaLoop(&somDia,   "sons/dia.wav",   0)) loopsOK |= 4;
    if (iniciaLoop(&somNoite, "sons/noite.wav", 0)) loopsOK |= 8;
    return 1;
}

void s11_shutdown(void)
{
    if (!audioOK) return;
    if (loopsOK & 1) ma_sound_uninit(&somFogo);
    if (loopsOK & 2) ma_sound_uninit(&somAgua);
    if (loopsOK & 4) ma_sound_uninit(&somDia);
    if (loopsOK & 8) ma_sound_uninit(&somNoite);
    ma_engine_uninit(&motorAudio);
    audioOK = 0; loopsOK = 0;
}

static S11Particula *novaParticula(void)
{
    int i;
    for (i = 0; i < S11_CAPACIDADE; i++)
        if (!particulas[i].vivo) { particulas[i].vivo = 1; return &particulas[i]; }
    return NULL;                            /* vetor cheio: a partícula se perde */
}

static void emitir(int tipo, float x, float y, float z, int n, float r, float g, float b)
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
    }
}

/* cor dos fragmentos e da poeira de cada material */
static void corBloco(int t, float *r, float *g, float *b)
{
    switch (t) {
        case GRAMA:  *r = .38f; *g = .68f; *b = .27f; break;
        case PEDRA:  *r = .56f; *g = .57f; *b = .60f; break;
        case TRONCO: *r = .53f; *g = .35f; *b = .21f; break;
        case AREIA:  *r = .85f; *g = .75f; *b = .46f; break;
        case FOLHA:  *r = .20f; *g = .53f; *b = .18f; break;
        case NEVE:   *r = .88f; *g = .94f; *b = .98f; break;
        case VIDRO:  *r = .62f; *g = .84f; *b = .91f; break;
        default:     *r = .53f; *g = .37f; *b = .25f;  /* terra */
    }
}

void s11_break(int tipo, float x, float y, float z)
{
    float r, g, b;
    corBloco(tipo, &r, &g, &b);
    tocarMaterial("quebrar", tipo);
    emitir(S11_FRAGMENTO, x + .5f, y + .5f, z + .5f, 19, r, g, b);
}
void s11_place(int tipo, float x, float y, float z)
{
    (void)x; (void)y; (void)z;
    tocarMaterial("colocar", tipo);
}
void s11_jump(float x, float y, float z)    { (void)x; (void)y; (void)z; tocarVar("pular"); }
void s11_collect(float x, float y, float z) { (void)x; (void)y; (void)z; tocarVar("coletar"); }
void s11_hit(float x, float y, float z)
{
    tocarVar("atingir");
    emitir(S11_FRAGMENTO, x, y, z, 9, .53f, .82f, .48f);
}
/* dano recebido: no golpe fatal, só o som de morte */
void s11_dano_jogador(int fatal)
{
    tocar(fatal ? "sons/morte_steve.wav" : "sons/dano_steve.wav");
}
void s11_splash(float x, float y, float z)
{
    tocarVar("respingo");
    emitir(S11_RESPINGO, x, y, z, 24, .35f, .75f, 1.f);
}
void s11_land(float x, float y, float z, int t)
{
    float r, g, b;
    if (t != AGUA) tocarMaterial("passo", t);
    corBloco(t, &r, &g, &b);
    emitir(S11_POEIRA, x, y + .08f, z, 14, r, g, b);
}

/* ------------------------------------------------------------------ */
/* A cada atualização: posição e direção do ouvinte (a câmera), volume */
/* e posição dos sons contínuos, passos a cada 0,8 bloco andado,      */
/* respingo ao entrar na água, fumaça e faíscas da fogueira e a       */
/* física das partículas (gravidade nos fragmentos e respingos).      */
/* ------------------------------------------------------------------ */

void s11_update(float dt, float x, float y, float z, float cx, float cy, float cz,
                float dx, float dy, float dz,
                int blocoPes, int noChao, float noiteMix, float gravidade,
                float fx, float fy, float fz, float ax, float ay, float az)
{
    int i;
    float plano;

    if (dt < 0) dt = 0;
    if (dt > .1f) dt = .1f;
    if (audioOK) {
        ma_engine_listener_set_position(&motorAudio, 0, cx, cy, cz);
        ma_engine_listener_set_direction(&motorAudio, 0, dx, dy, dz);
        if (loopsOK & 1) { ma_sound_set_position(&somFogo, fx, fy, fz); ma_sound_set_volume(&somFogo, .40f); }
        if (loopsOK & 2) {
            /* NAN quando não há água por perto (fonteDeAgua) */
            if (isfinite(ax) && isfinite(ay) && isfinite(az)) {
                ma_sound_set_position(&somAgua, ax, ay, az); ma_sound_set_volume(&somAgua, .64f);
            } else ma_sound_set_volume(&somAgua, 0.0f);
        }
        if (loopsOK & 4) ma_sound_set_volume(&somDia,   .20f * (1.0f - noiteMix));
        if (loopsOK & 8) ma_sound_set_volume(&somNoite, .20f * noiteMix);
    }

    plano = sqrtf((x - passoAntigoX) * (x - passoAntigoX) + (z - passoAntigoZ) * (z - passoAntigoZ));
    if (primeiroPasso) { plano = 0; primeiroPasso = 0; }
    if (noChao && blocoPes != VAZIO && plano > .002f && plano < 1.7f) {
        passosAcumulados += plano;
        while (passosAcumulados >= .8f) {
            if (blocoPes == AGUA) tocarVar("respingo");
            else                  tocarMaterial("passo", blocoPes);
            passosAcumulados -= .8f;
        }
    }
    if (!noChao) passosAcumulados = 0;
    passoAntigoX = x; passoAntigoZ = z;
    if (blocoPes == AGUA && !estavaNaAgua) { s11_splash(x, y + .08f, z); estavaNaAgua = 1; }
    if (blocoPes != AGUA) estavaNaAgua = 0;

    acumuladorFogo += dt;
    while (acumuladorFogo > .12f) {
        acumuladorFogo -= .12f;
        emitir(S11_FUMACA, fx, fy + .45f, fz, 1, .44f, .45f, .47f);
        if (s11rand() > .48f) emitir(S11_FAISCA, fx, fy + .4f, fz, 1, 1.f, .57f, .12f);
    }

    for (i = 0; i < S11_CAPACIDADE; i++) if (particulas[i].vivo) {
        S11Particula *q = &particulas[i];
        float restante;

        q->vida -= dt;
        if (q->vida <= 0) { q->vivo = 0; continue; }
        if (q->tipo == S11_FRAGMENTO || q->tipo == S11_RESPINGO) q->vy -= gravidade * dt;
        if (q->tipo == S11_POEIRA) q->vy -= .9f * dt;
        q->x += q->vx * dt; q->y += q->vy * dt; q->z += q->vz * dt;
        if (q->tipo == S11_FUMACA) q->tamanho += .13f * dt;
        restante = q->vida / q->total;
        if (q->tipo == S11_FRAGMENTO)    q->alpha = 1.0f;
        else if (q->tipo == S11_FUMACA)  q->alpha = .54f * restante;
        else if (q->tipo == S11_FAISCA) { q->r = 1.f; q->g = .12f + .76f * restante; q->b = .04f; q->alpha = restante; }
        else                              q->alpha = .8f * restante;
    }
}

int s11_count(void)
{
    int i, n = 0;
    for (i = 0; i < S11_CAPACIDADE; i++) n += particulas[i].vivo;
    return n;
}

static void desenhaParticula(S11Particula *q)
{
    float c = q->tamanho;
    glColor4f(q->r, q->g, q->b, q->alpha);
    glPushMatrix();
    glTranslatef(q->x, q->y, q->z);
    desenhaBillboard(c, -c, c, 0, 0, 0, 0);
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
        if (particulas[i].vivo && particulas[i].tipo == S11_FRAGMENTO)
            desenhaParticula(&particulas[i]);
    glPopAttrib();
}

/* posição de uma partícula semitransparente, para a fila; 0 se não é */
int s11_posicao_transparente(int i, float *x, float *y, float *z)
{
    if (i < 0 || i >= S11_CAPACIDADE || !particulas[i].vivo ||
        particulas[i].tipo == S11_FRAGMENTO) return 0;
    *x = particulas[i].x; *y = particulas[i].y; *z = particulas[i].z;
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
    glBlendFunc(GL_SRC_ALPHA, particulas[i].tipo == S11_FAISCA ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
    desenhaParticula(&particulas[i]);
    glPopAttrib();
}
