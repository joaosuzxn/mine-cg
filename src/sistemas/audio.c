#include "jogo.h"
#include "entidades/jogador.h"
#include "mundo/mundo.h"
#include "render/render.h"
#include "sistemas/audio.h"
#include "sistemas/particulas.h"


/* Semana 11: áudio pela miniaudio, biblioteca de um arquivo só (domínio
   público ou MIT-0, https://github.com/mackron/miniaudio). Com
   -DS11_SEM_AUDIO o jogo compila sem ela: as funções abaixo só fingem
   que não há dispositivo de som, e as partículas continuam. */
#ifdef S11_SEM_AUDIO
#define MA_SUCCESS 0
#define MA_TRUE 1
#define MA_FALSE 0
#define MA_SOUND_FLAG_DECODE 0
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
/* ÁUDIO (semana 11)                                                  */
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
/* As partículas (fragmentos, fumaça, faíscas, respingos, poeira)     */
/* ficam em particulas.c; aqui só se pede para emiti-las com o som.   */
/*                                                                    */
/* Os sons são tocados nos eventos e em atualiza(), nunca no desenho. */
/* ================================================================== */


#define PISCINA_SONS 8      /* sons de evento tocando ao mesmo tempo, com volume pela distância */

/* Todo o estado do áudio num lugar só. A struct fica aqui e não em audio.h
   porque o tipo ma_engine vem da miniaudio (ou dos stubs de S11_SEM_AUDIO),
   e nenhum outro módulo precisa enxergá-la. */
typedef struct {
    ma_engine motor;
    ma_sound fogo, agua, dia, noite, wepinky;
    int ok, loopsOK;
    float passoAntigoX, passoAntigoZ, passosAcumulados;
    int primeiroPasso, estavaNaAgua, cabecaNaAgua;
    float acumuladorFogo, acumuladorBolha;
    uint32_t rng;                           /* sorteio das variantes de som */
    int ultimaVariante;
    ma_sound piscina[PISCINA_SONS];         /* sons de evento com volume próprio (explosão, arco...) */
    int piscinaOK;                          /* bits: quais posições da piscina estão iniciadas */
    int piscinaProxima;                     /* próxima a reusar: a mais antiga */
    float intensidadeWepinky;               /* 0 a 1, de s11_wepinky: o quanto se está dentro do bioma */
} Audio;

static Audio audio = { .primeiroPasso = 1, .rng = 0x71A0D11u, .ultimaVariante = -1 };

static void tocar(const char *arq)
{
    if (audio.ok) {
        ma_result r = ma_engine_play_sound(&audio.motor, arq, NULL);
        if (r != MA_SUCCESS) fprintf(stderr, "[Semana11] WAV indisponivel: %s\n", arq);
    }
}

/* Sorteia a variante (sons/x.wav, x_2.wav, x_3.wav) sem repetir a anterior
   e monta o caminho; sorteio próprio, que não mexe nas partículas */
static void caminhoDaVariante(const char *prefixo, char *caminho, size_t n)
{
    int v;

    audio.rng = 1664525u * audio.rng + 1013904223u;
    v = (int)((audio.rng >> 16) % 3u);
    if (v == audio.ultimaVariante) v = (v + 1) % 3;
    audio.ultimaVariante = v;
    if (v == 0) snprintf(caminho, n, "sons/%s.wav", prefixo);
    else        snprintf(caminho, n, "sons/%s_%d.wav", prefixo, v + 1);
}

/* Três variantes de cada som curto */
static void tocarVar(const char *prefixo)
{
    char caminho[96];

    caminhoDaVariante(prefixo, caminho, sizeof caminho);
    tocar(caminho);
}

/* Volume pela distância ao jogador: cheio até 4 blocos, cai em linha reta
   até zero em 48 blocos. Sem espacialização da miniaudio: o volume é todo
   nosso e o som de um zumbi longe não precisa de lado nem de direção. */
static float volumePelaDistancia(float d)
{
    if (d <= 4.0f) return 1.0f;
    if (d >= 48.0f) return 0.0f;
    return (48.0f - d) / 44.0f;
}

/* Toca um WAV com o volume que a distância do ponto ao jogador pede. Usa
   uma piscina fixa de 8 sons: quando enche, a posição mais antiga é
   reiniciada (uninit + init), então nada é alocado por quadro, só no evento.
   Abaixo de 0,02 de volume nem toca. */
static void tocaNaPiscina(const char *arq, float x, float y, float z)
{
    float dx = x - jogador.corpo.x, dy = y - jogador.corpo.y, dz = z - jogador.corpo.z;
    float vol = volumePelaDistancia(sqrtf(dx * dx + dy * dy + dz * dz));
    int i;

    if (!audio.ok || vol < 0.02f) return;
    i = audio.piscinaProxima;
    audio.piscinaProxima = (i + 1) % PISCINA_SONS;
    if (audio.piscinaOK & (1 << i)) { ma_sound_uninit(&audio.piscina[i]); audio.piscinaOK &= ~(1 << i); }
    if (ma_sound_init_from_file(&audio.motor, arq, MA_SOUND_FLAG_DECODE, NULL, NULL, &audio.piscina[i]) != MA_SUCCESS) {
        fprintf(stderr, "[Semana11] WAV indisponivel: %s\n", arq);
        return;
    }
    audio.piscinaOK |= 1 << i;
    ma_sound_set_spatialization_enabled(&audio.piscina[i], MA_FALSE);
    ma_sound_set_volume(&audio.piscina[i], vol);
    ma_sound_start(&audio.piscina[i]);
}

/* Dois sons do batom (x.wav e x_2.wav), sorteados com o mesmo gerador das variantes */
static void tocaDuasNaPiscina(const char *prefixo, float x, float y, float z)
{
    char caminho[96];

    audio.rng = 1664525u * audio.rng + 1013904223u;
    if ((audio.rng >> 16) & 1u) snprintf(caminho, sizeof caminho, "sons/%s_2.wav", prefixo);
    else                        snprintf(caminho, sizeof caminho, "sons/%s.wav", prefixo);
    tocaNaPiscina(caminho, x, y, z);
}

/* Variante sorteada como em tocarVar, mas pela piscina */
static void tocaVarNaPiscina(const char *prefixo, float x, float y, float z)
{
    char caminho[96];

    caminhoDaVariante(prefixo, caminho, sizeof caminho);
    tocaNaPiscina(caminho, x, y, z);
}

static const char *materialSom(int tipo)
{
    switch (tipo) {
        case PEDRA: case MINERIO_DIAMANTE: case TERRACOTA: case OBSIDIANA:
        case MOEDOR: case DOURADO: case PLASTICO_ROSA: case ESTEIRA:
            return "pedra";
        case TRONCO: case CAULE_COGUMELO: case CHAPEU_COGUMELO: case CERCA:
        case TOCHA: case TOCHA_NORTE: case TOCHA_SUL: case TOCHA_LESTE: case TOCHA_OESTE:
            return "madeira";
        case AREIA: case AREIA_ROSA: return "areia";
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
    if (!audio.ok) return;
    if (audio.loopsOK & 1) ma_sound_set_volume(&audio.fogo, 0);
    if (audio.loopsOK & 2) ma_sound_set_volume(&audio.agua, 0);
    if (audio.loopsOK & 4) ma_sound_set_volume(&audio.dia, 0);
    if (audio.loopsOK & 8) ma_sound_set_volume(&audio.noite, 0);
    if (audio.loopsOK & 16) ma_sound_set_volume(&audio.wepinky, 0);
    audio.primeiroPasso = 1;
    audio.passosAcumulados = 0;
}

static int iniciaLoop(ma_sound *som, const char *arq, int posicional)
{
    if (ma_sound_init_from_file(&audio.motor, arq, 0, NULL, NULL, som) != MA_SUCCESS) return 0;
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
    particulas.rng = 0xA11CE11u; audio.rng = 0x71A0D11u; audio.ultimaVariante = -1;
    audio.ok = 0; audio.loopsOK = 0; audio.piscinaOK = 0; audio.piscinaProxima = 0;
    audio.primeiroPasso = 1; audio.passosAcumulados = 0; audio.estavaNaAgua = 0; audio.cabecaNaAgua = 0;
    audio.acumuladorFogo = 0; audio.acumuladorBolha = 0; audio.intensidadeWepinky = 0;
    memset(particulas.lista, 0, sizeof particulas.lista);
    if (ma_engine_init(NULL, &audio.motor) != MA_SUCCESS) {
        fprintf(stderr, "[Semana11] Sem dispositivo de audio; particulas continuam ativas.\n");
        return 0;
    }
    audio.ok = 1;
    if (iniciaLoop(&audio.fogo,  "sons/fogo.wav",  1)) audio.loopsOK |= 1;
    if (iniciaLoop(&audio.agua,  "sons/agua.wav",  1)) audio.loopsOK |= 2;
    if (iniciaLoop(&audio.dia,   "sons/dia.wav",   0)) audio.loopsOK |= 4;
    if (iniciaLoop(&audio.noite, "sons/noite.wav", 0)) audio.loopsOK |= 8;
    if (iniciaLoop(&audio.wepinky, "sons/wepinky.wav", 0)) audio.loopsOK |= 16;
    return 1;
}

void s11_shutdown(void)
{
    if (!audio.ok) return;
    if (audio.loopsOK & 1) ma_sound_uninit(&audio.fogo);
    if (audio.loopsOK & 2) ma_sound_uninit(&audio.agua);
    if (audio.loopsOK & 4) ma_sound_uninit(&audio.dia);
    if (audio.loopsOK & 8) ma_sound_uninit(&audio.noite);
    if (audio.loopsOK & 16) ma_sound_uninit(&audio.wepinky);
    for (int i = 0; i < PISCINA_SONS; i++)
        if (audio.piscinaOK & (1 << i)) ma_sound_uninit(&audio.piscina[i]);
    ma_engine_uninit(&audio.motor);
    audio.ok = 0; audio.loopsOK = 0; audio.piscinaOK = 0;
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
/* Um golpe no bloco que ainda resiste: o metal da picareta na pedra ou o som
   de pisar no material, com poucas lascas saindo da face */
void s11_lasca(int tipo, int metal, float x, float y, float z)
{
    float r, g, b;
    corBloco(tipo, &r, &g, &b);
    if (metal) tocarVar("picareta");
    else       tocarMaterial("passo", tipo);
    emitir(S11_FRAGMENTO, x, y, z, 3, r, g, b);
}
void s11_tiro(void)    { tocarVar("tiro"); }
void s11_recarga(void) { tocar("sons/recarga.wav"); }
void s11_queda(void)   { tocar("sons/queda.wav"); }
void s11_vitoria(void) { tocar("sons/vitoria.wav"); }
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

/* Sons dos inimigos noturnos: o volume vem da distância ao jogador */
void s11_explosao(float x, float y, float z)     { tocaVarNaPiscina("explosao", x, y, z); }
void s11_pavio(float x, float y, float z)        { tocaNaPiscina("sons/pavio.wav", x, y, z); }
void s11_arco(float x, float y, float z)         { tocaVarNaPiscina("arco", x, y, z); }
void s11_flecha_crava(float x, float y, float z) { tocaVarNaPiscina("flecha_crava", x, y, z); }

/* Sons do batom: o sibilo com respingo do bote e o estalo da investida */
void s11_batom_bote(float x, float y, float z)    { tocaDuasNaPiscina("batom_bote", x, y, z); }
void s11_batom_golpe(float x, float y, float z) { tocaDuasNaPiscina("batom_golpe", x, y, z); }

void s11_moedor(float x, float y, float z)     { tocaNaPiscina("sons/moedor.wav", x, y, z); }
void s11_perfuminho(float x, float y, float z) { tocaNaPiscina("sons/perfuminho.wav", x, y, z); }

/* Guarda o quanto se está no WePinky (ceu.wepinky, 0 a 1); s11_update põe o
   laço do WePinky com volume proporcional e abaixa o ambiente de dia e noite */
void s11_wepinky(float intensidade)
{
    audio.intensidadeWepinky = intensidade < 0.0f ? 0.0f : (intensidade > 1.0f ? 1.0f : intensidade);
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
    float plano;

    if (dt < 0) dt = 0;
    if (dt > .1f) dt = .1f;
    if (audio.ok) {
        ma_engine_listener_set_position(&audio.motor, 0, cx, cy, cz);
        ma_engine_listener_set_direction(&audio.motor, 0, dx, dy, dz);
        if (audio.loopsOK & 1) { ma_sound_set_position(&audio.fogo, fx, fy, fz); ma_sound_set_volume(&audio.fogo, .40f); }
        if (audio.loopsOK & 2) {
            /* NAN quando não há água por perto (fonteDeAgua) */
            if (isfinite(ax) && isfinite(ay) && isfinite(az)) {
                ma_sound_set_position(&audio.agua, ax, ay, az); ma_sound_set_volume(&audio.agua, .64f);
            } else ma_sound_set_volume(&audio.agua, 0.0f);
        }
        {
            float abafa = 1.0f - 0.4f * audio.intensidadeWepinky;   /* no WePinky o ambiente comum abaixa */

            if (audio.loopsOK & 4) ma_sound_set_volume(&audio.dia,   .20f * (1.0f - noiteMix) * abafa);
            if (audio.loopsOK & 8) ma_sound_set_volume(&audio.noite, .20f * noiteMix * abafa);
            if (audio.loopsOK & 16) ma_sound_set_volume(&audio.wepinky, .35f * audio.intensidadeWepinky);
        }
    }

    plano = sqrtf((x - audio.passoAntigoX) * (x - audio.passoAntigoX) + (z - audio.passoAntigoZ) * (z - audio.passoAntigoZ));
    if (audio.primeiroPasso) { plano = 0; audio.primeiroPasso = 0; }
    if (noChao && blocoPes != VAZIO && plano > .002f && plano < 1.7f) {
        audio.passosAcumulados += plano;
        while (audio.passosAcumulados >= .8f) {
            if (blocoPes == AGUA) tocarVar("respingo");
            else                  tocarMaterial("passo", blocoPes);
            audio.passosAcumulados -= .8f;
        }
    }
    if (!noChao) audio.passosAcumulados = 0;
    audio.passoAntigoX = x; audio.passoAntigoZ = z;
    if (blocoPes == AGUA && !audio.estavaNaAgua) { s11_splash(x, y + .08f, z); audio.estavaNaAgua = 1; }
    if (blocoPes != AGUA) audio.estavaNaAgua = 0;

    /* debaixo d'água: o som ao mergulhar a cabeça e, enquanto ela estiver lá,
       bolhas que saem logo à frente do rosto (em primeira pessoa, à vista) */
    {
        int submersa = blocoNoMundo((int)floorf(x), (int)floorf(y + ALTURA_OLHOS), (int)floorf(z)) == AGUA;
        float bx = x + 1.2f * dx, by = y + ALTURA_OLHOS - .4f + dy, bz = z + 1.2f * dz;

        if (submersa && !audio.cabecaNaAgua) {
            tocar("sons/mergulho.wav");
            emitir(S11_BOLHA, bx, by, bz, 14, .75f, .90f, 1.f);
            audio.acumuladorBolha = 0;
        }
        audio.cabecaNaAgua = submersa;
        if (submersa) audio.acumuladorBolha += dt;
        while (audio.acumuladorBolha > INTERVALO_BOLHA) {
            audio.acumuladorBolha -= INTERVALO_BOLHA;
            emitir(S11_BOLHA, bx, by, bz, 1, .75f, .90f, 1.f);
        }
    }

    audio.acumuladorFogo += dt;
    while (audio.acumuladorFogo > .12f) {
        audio.acumuladorFogo -= .12f;
        emitir(S11_FUMACA, fx, fy + .45f, fz, 1, .44f, .45f, .47f);
        if (s11rand() > .48f) emitir(S11_FAISCA, fx, fy + .4f, fz, 1, 1.f, .57f, .12f);
    }
    fumacaDasTochas(dt);        /* as tochas por perto, também sem áudio */

    atualizaParticulas(dt, gravidade);
}

